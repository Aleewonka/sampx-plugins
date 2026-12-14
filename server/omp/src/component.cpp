#include "component.hpp"
#include "version.hpp"

#include <Server/Components/Pawn/Impl/pawn_natives.hpp>
#include <Server/Components/Pawn/Impl/pawn_impl.hpp>

#include <cctype>

namespace sx::omp {

SampXComponent* SampXComponent::instance_ = nullptr;

SampXComponent::SampXComponent() {
    instance_ = this;
}

SampXComponent::~SampXComponent() {
    httpServer_.Stop();

    if (vehicles_) {
        vehicles_->getEventDispatcher().removeEventHandler(this);
        vehicles_->getPoolEventDispatcher().removeEventHandler(this);
    }
    if (pawn_) {
        pawn_->getEventDispatcher().removeEventHandler(this);
    }
    if (core_) {
        core_->getEventDispatcher().removeEventHandler(this);
        core_->getPlayers().getPlayerConnectDispatcher().removeEventHandler(this);
        core_->getPlayers().getPlayerStreamDispatcher().removeEventHandler(this);
        core_->getPlayers().getPlayerTextDispatcher().removeEventHandler(this);
    }
    if (instance_ == this) {
        instance_ = nullptr;
    }
}

SampXComponent* SampXComponent::Instance() {
    return instance_;
}

StringView SampXComponent::componentName() const {
    return "SampX";
}

SemanticVersion SampXComponent::componentVersion() const {
    return {
        static_cast<uint8_t>(SAMPX_VERSION_MAJOR),
        static_cast<uint8_t>(SAMPX_VERSION_MINOR),
        static_cast<uint8_t>(SAMPX_VERSION_PATCH),
        static_cast<uint16_t>(SAMPX_VERSION_PRERELEASE)
    };
}

void SampXComponent::provideConfiguration(ILogger&, IEarlyConfig& config, bool defaults) {
    int* netPort = config.getInt("network.port");
    const int serverPort = (netPort && *netPort > 0 && *netPort <= 65535) ? *netPort : 7777;

    if (defaults) {
        config.setString("sampx.asset_url", "");
        config.setBool("sampx.http.enabled", true);
        config.setInt("sampx.http.port", serverPort);
        config.setString("sampx.http.dir", "sampx_assets");
        config.setInt("sampx.http.max_connections", 64);
        config.setInt("sampx.http.max_per_ip", 4);
    } else {
        if (config.getType("sampx.asset_url") == ConfigOptionType_None) {
            config.setString("sampx.asset_url", "");
        }
        if (config.getType("sampx.http.enabled") == ConfigOptionType_None) {
            config.setBool("sampx.http.enabled", true);
        }
        if (config.getType("sampx.http.port") == ConfigOptionType_None) {
            config.setInt("sampx.http.port", serverPort);
        }
        if (config.getType("sampx.http.dir") == ConfigOptionType_None) {
            config.setString("sampx.http.dir", "sampx_assets");
        }
        if (config.getType("sampx.http.max_connections") == ConfigOptionType_None) {
            config.setInt("sampx.http.max_connections", 64);
        }
        if (config.getType("sampx.http.max_per_ip") == ConfigOptionType_None) {
            config.setInt("sampx.http.max_per_ip", 4);
        }
    }

    StringView assetUrl = config.getString("sampx.asset_url");
    session_.SetDefaultAssetUrl(std::string(assetUrl.data(), assetUrl.size()));

    httpCfg_.enabled = config.getBool("sampx.http.enabled") ? *config.getBool("sampx.http.enabled") : true;
    int* httpPort = config.getInt("sampx.http.port");
    httpCfg_.port = (httpPort && *httpPort > 0 && *httpPort <= 65535) ? *httpPort : serverPort;

    StringView httpDir = config.getString("sampx.http.dir");
    if (!httpDir.empty()) {
        httpCfg_.dir.assign(httpDir.data(), httpDir.size());
    }

    int* maxConn = config.getInt("sampx.http.max_connections");
    httpCfg_.maxConnections = (maxConn && *maxConn > 0) ? *maxConn : 64;

    int* maxPerIp = config.getInt("sampx.http.max_per_ip");
    httpCfg_.maxPerIp = (maxPerIp && *maxPerIp > 0) ? *maxPerIp : 4;
}

void SampXComponent::onLoad(ICore* core) {
    core_ = core;
    core_->getEventDispatcher().addEventHandler(this);
    core_->getPlayers().getPlayerConnectDispatcher().addEventHandler(this);
    core_->getPlayers().getPlayerStreamDispatcher().addEventHandler(this);
    // Highest priority consumes `/sx ` client protocol messages before Pawn OnPlayerCommandText.
    core_->getPlayers().getPlayerTextDispatcher().addEventHandler(this, EventPriority_Highest);
    setAmxLookups(core_);
}

void SampXComponent::onInit(IComponentList* components) {
    pawn_ = components->queryComponent<IPawnComponent>();
    models_ = components->queryComponent<ICustomModelsComponent>();
    vehicles_ = components->queryComponent<IVehiclesComponent>();
    objects_ = components->queryComponent<IObjectsComponent>();

    if (pawn_) {
        setAmxFunctions(pawn_->getAmxFunctions());
        setAmxLookups(components);
        pawn_->getEventDispatcher().addEventHandler(this);
    }
    if (vehicles_) {
        vehicles_->getEventDispatcher().addEventHandler(this);
        vehicles_->getPoolEventDispatcher().addEventHandler(this);
    }

    if (httpCfg_.enabled) {
        bool started = httpServer_.Start(httpCfg_);
        httpServer_.FlushLogs([this](const std::string& line) {
            if (core_) core_->printLn("[sampx_http] %s", line.c_str());
        });
        if (started && core_) {
            core_->printLn("  sampx v%d.%d.%d loaded: HTTP serving '%s' on TCP port %d",
                           SAMPX_VERSION_MAJOR, SAMPX_VERSION_MINOR, SAMPX_VERSION_PATCH,
                           httpServer_.Config().dir.c_str(), httpServer_.Config().port);
        }
    } else if (core_) {
        core_->printLn("  sampx v%d.%d.%d loaded (embedded HTTP disabled).",
                       SAMPX_VERSION_MAJOR, SAMPX_VERSION_MINOR, SAMPX_VERSION_PATCH);
    }
}

void SampXComponent::onReady() {}

void SampXComponent::onFree(IComponent* component) {
    if (component == pawn_) {
        setAmxFunctions();
        pawn_ = nullptr;
    } else if (component == models_) {
        models_ = nullptr;
    } else if (component == vehicles_) {
        vehicles_ = nullptr;
    } else if (component == objects_) {
        objects_ = nullptr;
    }
}

void SampXComponent::free() {
    delete this;
}

void SampXComponent::reset() {
    hintElapsed_ = Microseconds{0};
    session_.Reset();
}

void SampXComponent::onTick(Microseconds elapsed, TimePoint now) {
    httpServer_.FlushLogs([this](const std::string& line) {
        if (core_) core_->printLn("[sampx_http] %s", line.c_str());
    });
    if (!core_) return;
    hintElapsed_ += elapsed;
    if (hintElapsed_ >= Milliseconds(kHintIntervalMs)) {
        hintElapsed_ = Microseconds{0};
        session_.TickHints(now, core_->getPlayers(), vehicles_, objects_);
    }
}

void SampXComponent::onAmxLoad(IPawnScript& script) {
    pawn_natives::AmxLoad(script.GetAMX());
}

void SampXComponent::onAmxUnload(IPawnScript&) {}

void SampXComponent::onPlayerConnect(IPlayer& player) {
    session_.OnPlayerConnect(player.getID());
}

void SampXComponent::onPlayerDisconnect(IPlayer& player, PeerDisconnectReason) {
    if (core_) {
        session_.OnPlayerDisconnect(player.getID(), core_->getPlayers());
    }
}

void SampXComponent::onPlayerStreamIn(IPlayer& player, IPlayer& forPlayer) {
    session_.SendSinglePedHint(forPlayer, player, Time::now());
}

bool SampXComponent::onPlayerCommandText(IPlayer& player, StringView message) {
    if (message.size() < 4 || !core_) return false;
    if (message[0] != '/' ||
        std::tolower(static_cast<unsigned char>(message[1])) != 's' ||
        std::tolower(static_cast<unsigned char>(message[2])) != 'x' ||
        message[3] != ' ') {
        return false;
    }

    ProtocolCallbacks cb;
    cb.onPlayerReady = [this](int pid, int client) { DispatchOnPlayerReady(pid, client); };
    cb.onPlayerUIClick = [this](int pid, int elem) { DispatchOnPlayerUIClick(pid, elem); };
    cb.onPlayerFileStatus = [this](int pid, const std::string& file, int ok) {
        DispatchOnPlayerFileStatus(pid, file, ok);
    };

    std::string_view payload(message.data() + 4, message.size() - 4);
    return session_.HandleClientCommand(player, core_->getPlayers(), vehicles_, objects_, payload, cb, Time::now());
}

void SampXComponent::onVehicleStreamIn(IVehicle& vehicle, IPlayer& player) {
    session_.SendSingleVehHint(player, vehicle, Time::now());
}

void SampXComponent::onPoolEntryDestroyed(IVehicle& vehicle) {
    session_.OnVehicleDestroyed(vehicle.getID());
}

template <typename Fn>
void SampXComponent::ForEachPawnScript(Fn&& fn) {
    if (!pawn_) return;
    if (IPawnScript* main = pawn_->mainScript()) {
        fn(*main);
    }
    for (IPawnScript* side : pawn_->sideScripts()) {
        if (side) fn(*side);
    }
}

void SampXComponent::DispatchOnPlayerReady(int playerid, int clientType) {
    ForEachPawnScript([playerid, clientType](IPawnScript& script) {
        script.Call("SX_OnPlayerReady", DefaultReturnValue_True, playerid, clientType);
    });
}

void SampXComponent::DispatchOnPlayerUIClick(int playerid, int elementId) {
    ForEachPawnScript([playerid, elementId](IPawnScript& script) {
        script.Call("SX_OnPlayerUIClick", DefaultReturnValue_True, playerid, elementId);
    });
}

void SampXComponent::DispatchOnPlayerFileStatus(int playerid, const std::string& file, int success) {
    ForEachPawnScript([playerid, &file, success](IPawnScript& script) {
        script.Call("SX_OnPlayerFileStatus", DefaultReturnValue_True, playerid, StringView(file), success);
    });
}

} // namespace sx::omp
