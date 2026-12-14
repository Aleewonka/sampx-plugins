#pragma once

#include <player.hpp>

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace sx::omp {

constexpr int kProtocolVersion = 1;
constexpr size_t kProtocolChunk = 120;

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

    bool HandleClientCommand(IPlayer& player, IPlayerPool& players, std::string_view payload, const ProtocolCallbacks& cb);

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

    int FindWeaponSkin(const std::string& name) const;
    int AddWeaponSkin(IPlayerPool& players, const std::string& name, int weaponModel, const std::string& dff, const std::string& txd);
    int SetPlayerWeaponSkin(IPlayerPool& players, int playerid, const std::string& name);
    int ResetPlayerWeaponSkin(IPlayerPool& players, int playerid, int weaponModel);
    bool HasPlayerWeaponSkin(int playerid, const std::string& name) const;

    static std::string FormatModelLine(const ModelEntry& entry);

private:
    void SyncPlayer(IPlayer& player) const;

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
    // playerid -> weaponModel -> skinName
    std::unordered_map<int, std::unordered_map<int, std::string>> playerWeaponSkins_;
};

} // namespace sx::omp
