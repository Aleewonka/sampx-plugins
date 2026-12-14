#pragma once

#include "http_server.hpp"
#include "protocol.hpp"

#include <Server/Components/CustomModels/custommodels.hpp>
#include <Server/Components/Objects/objects.hpp>
#include <Server/Components/Pawn/pawn.hpp>
#include <Server/Components/Vehicles/vehicles.hpp>
#include <sdk.hpp>

namespace sx::omp {

struct ISampXComponent : IComponent {
    PROVIDE_UID(0x53414D50584F4D50);
};

class SampXComponent final : public ISampXComponent,
                             public CoreEventHandler,
                             public PawnEventHandler,
                             public PlayerConnectEventHandler,
                             public PlayerStreamEventHandler,
                             public PlayerTextEventHandler,
                             public VehicleEventHandler,
                             public PoolEventHandler<IVehicle> {
public:
    SampXComponent();
    ~SampXComponent() override;

    static SampXComponent* Instance();

    StringView componentName() const override;
    SemanticVersion componentVersion() const override;

    void onLoad(ICore* core) override;
    void onInit(IComponentList* components) override;
    void onReady() override;
    void onFree(IComponent* component) override;
    void provideConfiguration(ILogger& logger, IEarlyConfig& config, bool defaults) override;
    void free() override;
    void reset() override;

    void onTick(Microseconds elapsed, TimePoint now) override;

    void onAmxLoad(IPawnScript& script) override;
    void onAmxUnload(IPawnScript& script) override;

    void onPlayerConnect(IPlayer& player) override;
    void onPlayerDisconnect(IPlayer& player, PeerDisconnectReason reason) override;

    void onPlayerStreamIn(IPlayer& player, IPlayer& forPlayer) override;

    bool onPlayerCommandText(IPlayer& player, StringView message) override;

    void onVehicleStreamIn(IVehicle& vehicle, IPlayer& player) override;

    void onPoolEntryDestroyed(IVehicle& vehicle) override;

    ICore* Core() const { return core_; }
    ICustomModelsComponent* Models() const { return models_; }
    IVehiclesComponent* Vehicles() const { return vehicles_; }
    IObjectsComponent* Objects() const { return objects_; }
    SessionManager& Sessions() { return session_; }
    const SessionManager& Sessions() const { return session_; }

private:
    void DispatchOnPlayerReady(int playerid, int clientType);
    void DispatchOnPlayerUIClick(int playerid, int elementId);
    void DispatchOnPlayerFileStatus(int playerid, const std::string& file, int success);

    template <typename Fn>
    void ForEachPawnScript(Fn&& fn);

    static SampXComponent* instance_;

    ICore* core_ = nullptr;
    IPawnComponent* pawn_ = nullptr;
    ICustomModelsComponent* models_ = nullptr;
    IVehiclesComponent* vehicles_ = nullptr;
    IObjectsComponent* objects_ = nullptr;

    HttpConfig httpCfg_;
    HttpAssetServer httpServer_;
    SessionManager session_;
    Microseconds hintElapsed_{0};
};

} // namespace sx::omp
