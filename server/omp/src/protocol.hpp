#pragma once

#include <Server/Components/Objects/objects.hpp>
#include <Server/Components/Vehicles/vehicles.hpp>
#include <player.hpp>

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace sx::omp {

constexpr int kProtocolVersion = 1;
constexpr size_t kProtocolChunk = 120;
constexpr size_t kMaxTrack = 16;
constexpr int kMaxHints = 16;
constexpr int kHintIntervalMs = 500;
constexpr int kHintFullEvery = 6;

enum ClientType : int {
    kClientNone = 0,
    kClient037R1 = 1,
    kClient03DL = 2,
    kClientAndroid = 3
};

enum ModelKind : int {
    kModelPed = 0,
    kModelVehicle = 1,
    kModelObject = 2,
    kModelWeapon = 3
};

enum DriveSide : int {
    kDriveAuto = 0,
    kDriveLHD = 1,
    kDriveRHD = 2
};

struct FileEntry {
    std::string name;
    std::string version;
    int size = 0;
};

struct ModelEntry {
    int kind = kModelPed;
    int carrier = 0;
    std::string dff;
    std::string txd;
    std::string col;
    float drawDist = 0.0f;
    bool optional = false;
    bool nativeDL = false;
};

struct VariantEntry {
    std::string name;
    int baseModel = 0;
    std::string dff;
    std::string txd;
};

struct WeaponSkinEntry {
    std::string name;
    int weaponModel = 0;
    std::string dff;
    std::string txd;
};

struct SoundEntry {
    int kind = 0;
    int id = 0;
    std::string line;
};

struct PlayerSession {
    bool active = false;
    int clientType = kClientNone;
};

struct TrackEntry {
    int handle = 0;
    int type = 0;
    int target = 0;
    TimePoint expire{};
    bool hasExpire = false;
};

struct HintVehState {
    Vector3 pos{};
    int engine = -1;
    bool valid = false;
};

struct HintPedState {
    Vector3 pos{};
    bool valid = false;
};

struct ProtocolCallbacks {
    std::function<void(int playerid, int clientType)> onPlayerReady;
    std::function<void(int playerid, int elementId)> onPlayerUIClick;
    std::function<void(int playerid, const std::string& file, int success)> onPlayerFileStatus;
};

class SessionManager {
public:
    void SetDefaultAssetUrl(const std::string& url);
    void SetAssetUrl(const std::string& url);
    void Reset();

    void OnPlayerConnect(int playerid);
    void OnPlayerDisconnect(int playerid, IPlayerPool& players);
    void OnVehicleDestroyed(int vehicleid);

    bool IsActive(int playerid) const;
    int GetClientType(int playerid) const;

    int Send(IPlayer* player, std::string_view line) const;
    void SendAll(IPlayerPool& players, std::string_view line) const;

    bool HandleClientCommand(IPlayer& player, IPlayerPool& players, IVehiclesComponent* vehicles,
                             IObjectsComponent* objects, std::string_view payload,
                             const ProtocolCallbacks& cb, TimePoint now);

    void TrackAdd(int playerid, int handle, int type, int target, int durationMs, TimePoint now);
    void TrackRemove(int playerid, int handle);
    void TrackClear(int playerid);

    void TickHints(TimePoint now, IPlayerPool& players, IVehiclesComponent* vehicles, IObjectsComponent* objects);
    void SendSinglePedHint(IPlayer& viewer, IPlayer& target, TimePoint now);
    void SendSingleVehHint(IPlayer& viewer, IVehicle& vehicle, TimePoint now);

    int AddFile(const std::string& name, const std::string& version = "1", int size = 0);
    int AddModelEntry(int kind, int carrier, const std::string& dff, const std::string& txd,
                      bool nativeDL, const std::string& col = "", float drawDist = 0.0f, bool optional = false);
    int EnableModel(IPlayer* player, int index) const;
    int DisableModel(IPlayer* player, int index) const;

    int AddSoundEntry(IPlayerPool& players, int kind, int id, const std::string& line);
    int RegisterIFP(const std::string& file);
    void SetDefaultTimecyc(const std::string& file);

    int AddVehicleVariant(IPlayerPool& players, const std::string& name, int baseModel, const std::string& dff, const std::string& txd);
    int SetVehicleVariant(IPlayerPool& players, int vehicleid, const std::string& name);
    int FindVariantBaseModel(const std::string& name) const;
    int GetVehicleCustomModel(int vehicleid) const;
    int SetVehicleDriveSide(IPlayerPool& players, int modelid, int side);
    int SetVehicleVariantDriveSide(IPlayerPool& players, const std::string& name, int side);

    int FindWeaponSkin(const std::string& name) const;
    int AddWeaponSkin(IPlayerPool& players, const std::string& name, int weaponModel, const std::string& dff, const std::string& txd);
    int SetPlayerWeaponSkin(IPlayerPool& players, int playerid, const std::string& name);
    int ResetPlayerWeaponSkin(IPlayerPool& players, int playerid, int weaponModel);
    bool HasPlayerWeaponSkin(int playerid, const std::string& name) const;

    static std::string FormatModelLine(const ModelEntry& entry);

private:
    void SyncPlayer(IPlayer& player) const;
    bool IsTracked(int playerid, int type, int target, TimePoint now);
    bool PlayerHasWeaponSkins(int playerid) const;
    bool HasEngineSound(int modelid) const;
    bool WantsPedHint(IPlayer& viewer, IPlayer& target, TimePoint now);
    bool WantsVehHint(IPlayer& viewer, IVehicle& vehicle, TimePoint now);
    void SendHintsForPlayer(IPlayer& viewer, IPlayerPool& players, IVehiclesComponent* vehicles,
                            IObjectsComponent* objects, bool full, TimePoint now,
                            const std::unordered_set<int>* movedPeds = nullptr,
                            const std::unordered_set<int>* movedVehs = nullptr);

    std::string defaultAssetUrl_;
    std::string assetUrl_;
    std::string defaultTimecyc_;

    std::vector<FileEntry> files_;
    std::vector<ModelEntry> models_;
    std::vector<VariantEntry> variants_;
    std::vector<WeaponSkinEntry> weaponSkins_;
    std::vector<SoundEntry> sounds_;
    std::vector<std::string> ifps_;

    std::unordered_map<int, PlayerSession> sessions_;
    std::unordered_map<int, std::string> vehicleVariants_;
    std::unordered_map<int, int> modelDriveSides_;
    std::unordered_map<std::string, int> variantDriveSides_;
    // playerid -> weaponModel -> skinName
    std::unordered_map<int, std::unordered_map<int, std::string>> playerWeaponSkins_;
    std::unordered_map<int, std::vector<TrackEntry>> tracked_;
    std::unordered_map<int, HintVehState> hintVeh_;
    std::unordered_map<int, HintPedState> hintPed_;
    int hintCycle_ = 0;
};

} // namespace sx::omp
