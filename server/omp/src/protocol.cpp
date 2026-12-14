#include "protocol.hpp"

#include <cctype>
#include <cstdio>
#include <cstdlib>

namespace sx::omp {

namespace {

bool IEquals(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i]))) {
            return false;
        }
    }
    return true;
}

std::string NextField(std::string_view src, size_t& pos) {
    if (pos >= src.size()) return {};
    size_t end = src.find('|', pos);
    if (end == std::string_view::npos) {
        std::string out(src.substr(pos));
        pos = src.size();
        return out;
    }
    std::string out(src.substr(pos, end - pos));
    pos = end + 1;
    return out;
}

int ParseInt(const std::string& s) {
    return s.empty() ? 0 : std::atoi(s.c_str());
}

int PlayerVehicleId(IPlayer& player) {
    if (auto* data = queryExtension<IPlayerVehicleData>(player)) {
        if (IVehicle* veh = data->getVehicle()) {
            return veh->getID();
        }
    }
    return 0;
}

std::string FormatPedHint(IPlayer& target) {
    const Vector3 pos = target.getPosition();
    char buf[64];
    std::snprintf(buf, sizeof(buf), "|p,%d,%d,%.0f,%.0f,%.0f",
                  target.getID(), PlayerVehicleId(target), pos.x, pos.y, pos.z);
    return std::string(buf);
}

std::string FormatVehHint(IVehicle& vehicle) {
    const Vector3 pos = vehicle.getPosition();
    const int engine = vehicle.getParams().engine != 0 ? 1 : 0;
    char buf[64];
    std::snprintf(buf, sizeof(buf), "|v,%d,%d,%.0f,%.0f,%.0f,%d",
                  vehicle.getID(), vehicle.getModel(), pos.x, pos.y, pos.z, engine);
    return std::string(buf);
}

bool MovedBeyondThreshold(const Vector3& a, const Vector3& b) {
    const Vector3 d = a - b;
    return (d.x * d.x + d.y * d.y + d.z * d.z) > 9.0f;
}

} // namespace

void SessionManager::SetDefaultAssetUrl(const std::string& url) {
    defaultAssetUrl_ = url;
    if (assetUrl_.empty()) {
        assetUrl_ = url;
    }
}

void SessionManager::SetAssetUrl(const std::string& url) {
    assetUrl_ = url;
}

void SessionManager::Reset() {
    assetUrl_ = defaultAssetUrl_;
    defaultTimecyc_.clear();
    files_.clear();
    models_.clear();
    variants_.clear();
    weaponSkins_.clear();
    sounds_.clear();
    ifps_.clear();
    sessions_.clear();
    vehicleVariants_.clear();
    modelDriveSides_.clear();
    variantDriveSides_.clear();
    playerWeaponSkins_.clear();
    tracked_.clear();
    hintVeh_.clear();
    hintPed_.clear();
    hintCycle_ = 0;
}

void SessionManager::OnPlayerConnect(int playerid) {
    sessions_[playerid] = PlayerSession{};
    playerWeaponSkins_.erase(playerid);
    tracked_.erase(playerid);
    hintPed_.erase(playerid);
}

void SessionManager::OnPlayerDisconnect(int playerid, IPlayerPool& players) {
    auto wsIt = playerWeaponSkins_.find(playerid);
    if (wsIt != playerWeaponSkins_.end() && !wsIt->second.empty()) {
        char buf[48];
        std::snprintf(buf, sizeof(buf), "wset|%d|-1|", playerid);
        SendAll(players, buf);
    }
    playerWeaponSkins_.erase(playerid);
    tracked_.erase(playerid);
    hintPed_.erase(playerid);
    sessions_.erase(playerid);
}

void SessionManager::OnVehicleDestroyed(int vehicleid) {
    vehicleVariants_.erase(vehicleid);
    hintVeh_.erase(vehicleid);
}

bool SessionManager::IsActive(int playerid) const {
    auto it = sessions_.find(playerid);
    return it != sessions_.end() && it->second.active;
}

int SessionManager::GetClientType(int playerid) const {
    auto it = sessions_.find(playerid);
    return it != sessions_.end() ? it->second.clientType : kClientNone;
}

int SessionManager::Send(IPlayer* player, std::string_view line) const {
    if (!player || !IsActive(player->getID())) return 0;

    size_t pos = 0;
    const size_t len = line.size();
    std::string buf;
    buf.reserve(4 + kProtocolChunk);

    do {
        size_t n = len - pos;
        if (n > kProtocolChunk) n = kProtocolChunk;
        size_t nextPos = pos + n;

        buf.assign("#SX:");
        buf.push_back(nextPos >= len ? '.' : '>');
        buf.append(line.substr(pos, n));

        player->sendClientMessage(Colour::White(), StringView(buf.data(), buf.size()));
        pos = nextPos;
    } while (pos < len);

    return 1;
}

void SessionManager::SendAll(IPlayerPool& players, std::string_view line) const {
    for (IPlayer* player : players.players()) {
        if (player && IsActive(player->getID())) {
            Send(player, line);
        }
    }
}

bool SessionManager::HandleClientCommand(IPlayer& player, IPlayerPool& players, IVehiclesComponent* vehicles,
                                         IObjectsComponent* objects, std::string_view payload,
                                         const ProtocolCallbacks& cb, TimePoint now) {
    size_t pos = 0;
    std::string cmd = NextField(payload, pos);
    const int playerid = player.getID();

    if (cmd == "hello") {
        (void)NextField(payload, pos); // protocol version
        std::string ver = NextField(payload, pos);

        int clientType = kClientNone;
        if (ver == "037R1") clientType = kClient037R1;
        else if (ver == "03DL") clientType = kClient03DL;
        else if (ver == "android") clientType = kClientAndroid;
        else return true;

        auto& session = sessions_[playerid];
        session.clientType = clientType;
        if (session.active) return true;

        session.active = true;
        std::string ack = "ack|" + std::to_string(kProtocolVersion) + "|" + assetUrl_;
        Send(&player, ack);
        if (clientType == kClientAndroid) {
            Send(&player, "me|" + std::to_string(playerid));
            TrackClear(playerid);
        }
        SyncPlayer(player);
        if (clientType == kClientAndroid) {
            SendHintsForPlayer(player, players, vehicles, objects, true, now);
        }
        if (cb.onPlayerReady) cb.onPlayerReady(playerid, clientType);
        return true;
    }

    if (!IsActive(playerid)) return true;

    if (cmd == "ui") {
        std::string sub = NextField(payload, pos);
        if (sub == "click") {
            int elementId = ParseInt(NextField(payload, pos));
            if (cb.onPlayerUIClick) cb.onPlayerUIClick(playerid, elementId);
        }
        return true;
    }

    if (cmd == "file") {
        std::string name = NextField(payload, pos);
        int success = ParseInt(NextField(payload, pos));
        if (!name.empty() && cb.onPlayerFileStatus) {
            cb.onPlayerFileStatus(playerid, name, success);
        }
        return true;
    }

    return true;
}

int SessionManager::AddFile(const std::string& name, const std::string& version, int size) {
    for (size_t i = 0; i < files_.size(); ++i) {
        if (IEquals(files_[i].name, name)) {
            files_[i].version = version;
            files_[i].size = size;
            return static_cast<int>(i);
        }
    }
    files_.push_back(FileEntry{name, version, size});
    return static_cast<int>(files_.size() - 1);
}

int SessionManager::AddModelEntry(int kind, int carrier, const std::string& dff, const std::string& txd,
                                  bool nativeDL, const std::string& col, float drawDist, bool optional) {
    models_.push_back(ModelEntry{kind, carrier, dff, txd, col, drawDist, optional, nativeDL});
    AddFile(dff);
    AddFile(txd);
    if (!col.empty()) AddFile(col);
    return static_cast<int>(models_.size() - 1);
}

std::string SessionManager::FormatModelLine(const ModelEntry& entry) {
    static constexpr const char* kKinds[] = {"ped", "veh", "obj", "wep"};
    const char* kindStr = (entry.kind >= 0 && entry.kind < 4) ? kKinds[entry.kind] : "obj";
    char buf[320];
    std::snprintf(buf, sizeof(buf), "model|%s|%d|%s|%s|%s|%.1f",
                  kindStr, entry.carrier, entry.dff.c_str(), entry.txd.c_str(), entry.col.c_str(), entry.drawDist);
    return std::string(buf);
}

int SessionManager::EnableModel(IPlayer* player, int index) const {
    if (index < 0 || static_cast<size_t>(index) >= models_.size()) return 0;
    return Send(player, FormatModelLine(models_[static_cast<size_t>(index)]));
}

int SessionManager::DisableModel(IPlayer* player, int index) const {
    if (index < 0 || static_cast<size_t>(index) >= models_.size()) return 0;
    char buf[48];
    std::snprintf(buf, sizeof(buf), "unmodel|%d", models_[static_cast<size_t>(index)].carrier);
    return Send(player, buf);
}

int SessionManager::AddSoundEntry(IPlayerPool& players, int kind, int id, const std::string& line) {
    for (size_t i = 0; i < sounds_.size(); ++i) {
        if (sounds_[i].kind == kind && sounds_[i].id == id) {
            sounds_[i].line = line;
            SendAll(players, line);
            return static_cast<int>(i);
        }
    }
    sounds_.push_back(SoundEntry{kind, id, line});
    SendAll(players, line);
    return static_cast<int>(sounds_.size() - 1);
}

int SessionManager::RegisterIFP(const std::string& file) {
    for (size_t i = 0; i < ifps_.size(); ++i) {
        if (IEquals(ifps_[i], file)) return static_cast<int>(i);
    }
    AddFile(file);
    ifps_.push_back(file);
    return static_cast<int>(ifps_.size() - 1);
}

void SessionManager::SetDefaultTimecyc(const std::string& file) {
    defaultTimecyc_ = file;
    if (!file.empty()) AddFile(file);
}

int SessionManager::AddVehicleVariant(IPlayerPool& players, const std::string& name, int baseModel, const std::string& dff, const std::string& txd) {
    int idx = -1;
    for (size_t i = 0; i < variants_.size(); ++i) {
        if (IEquals(variants_[i].name, name)) {
            idx = static_cast<int>(i);
            variants_[i].baseModel = baseModel;
            variants_[i].dff = dff;
            variants_[i].txd = txd;
            break;
        }
    }
    if (idx == -1) {
        variants_.push_back(VariantEntry{name, baseModel, dff, txd});
        idx = static_cast<int>(variants_.size() - 1);
    }
    AddFile(dff);
    AddFile(txd);

    char buf[256];
    std::snprintf(buf, sizeof(buf), "vvar|%s|%d|%s|%s", name.c_str(), baseModel, dff.c_str(), txd.c_str());
    SendAll(players, buf);
    return idx;
}

int SessionManager::SetVehicleVariant(IPlayerPool& players, int vehicleid, const std::string& name) {
    if (vehicleid < 0) return 0;

    std::string resolved;
    if (!name.empty()) {
        bool found = false;
        for (const auto& v : variants_) {
            if (IEquals(v.name, name)) {
                resolved = v.name;
                found = true;
                break;
            }
        }
        if (!found) return 0;
        vehicleVariants_[vehicleid] = resolved;
    } else {
        vehicleVariants_.erase(vehicleid);
    }

    char buf[96];
    std::snprintf(buf, sizeof(buf), "vset|%d|%s", vehicleid, resolved.c_str());
    SendAll(players, buf);
    return 1;
}

int SessionManager::FindVariantBaseModel(const std::string& name) const {
    for (const auto& v : variants_) {
        if (IEquals(v.name, name)) return v.baseModel;
    }
    return 0;
}

int SessionManager::GetVehicleCustomModel(int vehicleid) const {
    auto it = vehicleVariants_.find(vehicleid);
    if (it == vehicleVariants_.end()) return 0;
    const std::string& name = it->second;
    if (name.size() < 3 || !IEquals(std::string_view(name.data(), 2), "cv")) return 0;
    return std::atoi(name.c_str() + 2);
}

int SessionManager::SetVehicleDriveSide(IPlayerPool& players, int modelid, int side) {
    if (modelid < 400 || modelid > 611 || side < kDriveAuto || side > kDriveRHD) return 0;
    if (side == kDriveAuto) modelDriveSides_.erase(modelid);
    else modelDriveSides_[modelid] = side;

    char buf[48];
    std::snprintf(buf, sizeof(buf), "vdrive|m|%d|%d", modelid, side);
    SendAll(players, buf);
    return 1;
}

int SessionManager::SetVehicleVariantDriveSide(IPlayerPool& players, const std::string& name, int side) {
    if (name.empty() || side < kDriveAuto || side > kDriveRHD) return 0;
    std::string resolved = name;
    for (const auto& v : variants_) {
        if (IEquals(v.name, name)) {
            resolved = v.name;
            break;
        }
    }
    for (auto it = variantDriveSides_.begin(); it != variantDriveSides_.end();) {
        if (IEquals(it->first, resolved)) it = variantDriveSides_.erase(it);
        else ++it;
    }
    if (side != kDriveAuto) variantDriveSides_[resolved] = side;

    char buf[96];
    std::snprintf(buf, sizeof(buf), "vdrive|v|%s|%d", resolved.c_str(), side);
    SendAll(players, buf);
    return 1;
}

int SessionManager::FindWeaponSkin(const std::string& name) const {
    for (size_t i = 0; i < weaponSkins_.size(); ++i) {
        if (IEquals(weaponSkins_[i].name, name)) return static_cast<int>(i);
    }
    return -1;
}

int SessionManager::AddWeaponSkin(IPlayerPool& players, const std::string& name, int weaponModel, const std::string& dff, const std::string& txd) {
    int idx = FindWeaponSkin(name);
    if (idx == -1) {
        weaponSkins_.push_back(WeaponSkinEntry{name, weaponModel, dff, txd});
        idx = static_cast<int>(weaponSkins_.size() - 1);
    } else {
        auto& entry = weaponSkins_[static_cast<size_t>(idx)];
        entry.weaponModel = weaponModel;
        entry.dff = dff;
        entry.txd = txd;
    }
    AddFile(dff);
    AddFile(txd);

    char buf[256];
    std::snprintf(buf, sizeof(buf), "wvar|%s|%d|%s|%s", name.c_str(), weaponModel, dff.c_str(), txd.c_str());
    SendAll(players, buf);
    return idx;
}

int SessionManager::SetPlayerWeaponSkin(IPlayerPool& players, int playerid, const std::string& name) {
    if (playerid < 0) return 0;
    int idx = FindWeaponSkin(name);
    if (idx == -1) return 0;

    const auto& entry = weaponSkins_[static_cast<size_t>(idx)];
    playerWeaponSkins_[playerid][entry.weaponModel] = entry.name;

    char buf[96];
    std::snprintf(buf, sizeof(buf), "wset|%d|%d|%s", playerid, entry.weaponModel, entry.name.c_str());
    SendAll(players, buf);
    return 1;
}

int SessionManager::ResetPlayerWeaponSkin(IPlayerPool& players, int playerid, int weaponModel) {
    if (playerid < 0) return 0;
    auto pIt = playerWeaponSkins_.find(playerid);
    if (pIt != playerWeaponSkins_.end()) {
        pIt->second.erase(weaponModel);
        if (pIt->second.empty()) playerWeaponSkins_.erase(pIt);
    }

    char buf[64];
    std::snprintf(buf, sizeof(buf), "wset|%d|%d|", playerid, weaponModel);
    SendAll(players, buf);
    return 1;
}

bool SessionManager::HasPlayerWeaponSkin(int playerid, const std::string& name) const {
    int idx = FindWeaponSkin(name);
    if (idx == -1) return false;
    auto pIt = playerWeaponSkins_.find(playerid);
    if (pIt == playerWeaponSkins_.end()) return false;
    const auto& entry = weaponSkins_[static_cast<size_t>(idx)];
    auto mIt = pIt->second.find(entry.weaponModel);
    return mIt != pIt->second.end() && IEquals(mIt->second, entry.name);
}

void SessionManager::SyncPlayer(IPlayer& player) const {
    const int clientType = GetClientType(player.getID());
    char buf[320];

    for (const auto& f : files_) {
        std::snprintf(buf, sizeof(buf), "file|%s|%s|%d", f.name.c_str(), f.version.c_str(), f.size);
        Send(&player, buf);
    }
    for (const auto& m : models_) {
        if (m.optional) continue;
        // 0.3.DL clients stream native AddCharModel/AddSimpleModel entries directly.
        if (m.nativeDL && clientType == kClient03DL) continue;
        Send(&player, FormatModelLine(m));
    }
    for (const auto& ifp : ifps_) {
        std::snprintf(buf, sizeof(buf), "ifp|%s", ifp.c_str());
        Send(&player, buf);
    }
    for (const auto& s : sounds_) {
        Send(&player, s.line);
    }
    for (const auto& v : variants_) {
        std::snprintf(buf, sizeof(buf), "vvar|%s|%d|%s|%s", v.name.c_str(), v.baseModel, v.dff.c_str(), v.txd.c_str());
        Send(&player, buf);
    }
    for (const auto& [vehId, varName] : vehicleVariants_) {
        std::snprintf(buf, sizeof(buf), "vset|%d|%s", vehId, varName.c_str());
        Send(&player, buf);
    }
    for (const auto& [modelid, side] : modelDriveSides_) {
        std::snprintf(buf, sizeof(buf), "vdrive|m|%d|%d", modelid, side);
        Send(&player, buf);
    }
    for (const auto& [varName, side] : variantDriveSides_) {
        std::snprintf(buf, sizeof(buf), "vdrive|v|%s|%d", varName.c_str(), side);
        Send(&player, buf);
    }
    for (const auto& w : weaponSkins_) {
        std::snprintf(buf, sizeof(buf), "wvar|%s|%d|%s|%s", w.name.c_str(), w.weaponModel, w.dff.c_str(), w.txd.c_str());
        Send(&player, buf);
    }
    for (const auto& [pid, map] : playerWeaponSkins_) {
        for (const auto& [weaponModel, skinName] : map) {
            std::snprintf(buf, sizeof(buf), "wset|%d|%d|%s", pid, weaponModel, skinName.c_str());
            Send(&player, buf);
        }
    }
    if (!defaultTimecyc_.empty()) {
        std::snprintf(buf, sizeof(buf), "tcyc|%s", defaultTimecyc_.c_str());
        Send(&player, buf);
    }
}

void SessionManager::TrackAdd(int playerid, int handle, int type, int target, int durationMs, TimePoint now) {
    if (GetClientType(playerid) != kClientAndroid || type == 0) return;

    auto& list = tracked_[playerid];
    size_t slot = list.size();
    size_t oldest = 0;

    for (size_t i = 0; i < list.size(); ++i) {
        if (list[i].type == 0 || list[i].handle == handle) {
            slot = i;
            break;
        }
        if (list[i].hasExpire && (!list[oldest].hasExpire || list[i].expire < list[oldest].expire)) {
            oldest = i;
        }
    }

    if (slot == list.size()) {
        if (list.size() < kMaxTrack) {
            list.emplace_back();
        } else {
            slot = oldest;
        }
    }

    TrackEntry& entry = list[slot];
    entry.handle = handle;
    entry.type = type;
    entry.target = target;
    if (durationMs > 0) {
        entry.expire = now + Milliseconds(durationMs);
        entry.hasExpire = true;
    } else {
        entry.expire = TimePoint{};
        entry.hasExpire = false;
    }
}

void SessionManager::TrackRemove(int playerid, int handle) {
    auto it = tracked_.find(playerid);
    if (it == tracked_.end()) return;
    for (auto& entry : it->second) {
        if (entry.handle == handle) entry.type = 0;
    }
}

void SessionManager::TrackClear(int playerid) {
    tracked_.erase(playerid);
}

bool SessionManager::IsTracked(int playerid, int type, int target, TimePoint now) {
    auto it = tracked_.find(playerid);
    if (it == tracked_.end()) return false;
    for (auto& entry : it->second) {
        if (entry.type != type || entry.target != target) continue;
        if (entry.hasExpire && now >= entry.expire) {
            entry.type = 0;
            continue;
        }
        return true;
    }
    return false;
}

bool SessionManager::PlayerHasWeaponSkins(int playerid) const {
    auto it = playerWeaponSkins_.find(playerid);
    return it != playerWeaponSkins_.end() && !it->second.empty();
}

bool SessionManager::HasEngineSound(int modelid) const {
    for (const auto& s : sounds_) {
        if (s.kind == 2 && s.id == modelid) return true;
    }
    return false;
}

bool SessionManager::WantsPedHint(IPlayer& viewer, IPlayer& target, TimePoint now) {
    const int targetId = target.getID();
    if (!PlayerHasWeaponSkins(targetId) && !IsTracked(viewer.getID(), 1, targetId, now)) return false;
    return &target == &viewer || target.isStreamedInForPlayer(viewer);
}

bool SessionManager::WantsVehHint(IPlayer& viewer, IVehicle& vehicle, TimePoint now) {
    const int vid = vehicle.getID();
    if (vehicleVariants_.find(vid) == vehicleVariants_.end() &&
        !HasEngineSound(vehicle.getModel()) &&
        !IsTracked(viewer.getID(), 2, vid, now)) {
        return false;
    }
    return vehicle.isStreamedInForPlayer(viewer);
}

void SessionManager::SendHintsForPlayer(IPlayer& viewer, IPlayerPool& players, IVehiclesComponent* vehicles,
                                        IObjectsComponent* objects, bool full, TimePoint now,
                                        const std::unordered_set<int>* movedPeds,
                                        const std::unordered_set<int>* movedVehs) {
    const int viewerId = viewer.getID();
    std::string line = "ent";
    int count = 0;

    auto flush = [&]() {
        if (count > 0) {
            Send(&viewer, line);
            line = "ent";
            count = 0;
        }
    };

    for (IPlayer* p : players.players()) {
        if (!p) continue;
        if (!full && movedPeds && movedPeds->find(p->getID()) == movedPeds->end()) continue;
        if (!WantsPedHint(viewer, *p, now)) continue;
        line += FormatPedHint(*p);
        if (++count >= kMaxHints) flush();
    }

    if (vehicles) {
        for (IVehicle* v : *vehicles) {
            if (!v) continue;
            if (!full && movedVehs && movedVehs->find(v->getID()) == movedVehs->end()) continue;
            if (!WantsVehHint(viewer, *v, now)) continue;
            line += FormatVehHint(*v);
            if (++count >= kMaxHints) flush();
        }
    }

    auto trIt = tracked_.find(viewerId);
    if (objects && trIt != tracked_.end()) {
        for (auto& entry : trIt->second) {
            if (count >= kMaxHints) break;
            if (entry.type != 3) continue;
            if (entry.hasExpire && now >= entry.expire) {
                entry.type = 0;
                continue;
            }
            IObject* obj = objects->get(entry.target);
            if (!obj) continue;
            const Vector3 pos = obj->getPosition();
            char buf[64];
            std::snprintf(buf, sizeof(buf), "|o,%d,0,%.2f,%.2f,%.2f", obj->getID(), pos.x, pos.y, pos.z);
            line += buf;
            ++count;
        }
    }

    flush();
}

void SessionManager::TickHints(TimePoint now, IPlayerPool& players, IVehiclesComponent* vehicles, IObjectsComponent* objects) {
    bool anyAndroid = false;
    for (const auto& [pid, session] : sessions_) {
        if (session.active && session.clientType == kClientAndroid) {
            anyAndroid = true;
            break;
        }
    }
    if (!anyAndroid) return;

    std::unordered_set<int> movedVehs;
    if (vehicles) {
        for (IVehicle* v : *vehicles) {
            if (!v) continue;
            const Vector3 pos = v->getPosition();
            const int engine = v->getParams().engine != 0 ? 1 : 0;
            auto& st = hintVeh_[v->getID()];
            if (!st.valid || st.engine != engine || MovedBeyondThreshold(pos, st.pos)) {
                st.pos = pos;
                st.engine = engine;
                st.valid = true;
                movedVehs.insert(v->getID());
            }
        }
    }

    std::unordered_set<int> movedPeds;
    for (IPlayer* p : players.players()) {
        if (!p) continue;
        const Vector3 pos = p->getPosition();
        auto& st = hintPed_[p->getID()];
        if (!st.valid || MovedBeyondThreshold(pos, st.pos)) {
            st.pos = pos;
            st.valid = true;
            movedPeds.insert(p->getID());
        }
    }

    const bool full = (++hintCycle_ % kHintFullEvery) == 0;
    for (IPlayer* viewer : players.players()) {
        if (viewer && IsActive(viewer->getID()) && GetClientType(viewer->getID()) == kClientAndroid) {
            SendHintsForPlayer(*viewer, players, vehicles, objects, full, now, &movedPeds, &movedVehs);
        }
    }
}

void SessionManager::SendSinglePedHint(IPlayer& viewer, IPlayer& target, TimePoint now) {
    if (!IsActive(viewer.getID()) || GetClientType(viewer.getID()) != kClientAndroid) return;
    if (!WantsPedHint(viewer, target, now)) return;
    Send(&viewer, "ent" + FormatPedHint(target));
}

void SessionManager::SendSingleVehHint(IPlayer& viewer, IVehicle& vehicle, TimePoint now) {
    if (!IsActive(viewer.getID()) || GetClientType(viewer.getID()) != kClientAndroid) return;
    if (!WantsVehHint(viewer, vehicle, now)) return;
    Send(&viewer, "ent" + FormatVehHint(vehicle));
}

} // namespace sx::omp
