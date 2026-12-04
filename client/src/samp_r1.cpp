#include "samp_bridge.h"

#include "plugin.h"
#include "common.h"
#include "CPed.h"
#include "CVehicle.h"
#include "CObject.h"

#include "sampapi/0.3.7-R1/CNetGame.h"
#include "sampapi/0.3.7-R1/CChat.h"
#include "sampapi/0.3.7-R1/CInput.h"
#include "sampapi/0.3.7-R1/CPlayerPool.h"
#include "sampapi/0.3.7-R1/CRemotePlayer.h"
#include "sampapi/0.3.7-R1/CPed.h"
#include "sampapi/0.3.7-R1/CVehiclePool.h"
#include "sampapi/0.3.7-R1/CObjectPool.h"
#include "sampapi/0.3.7-R1/CObject.h"
#include "sampapi/0.3.7-R1/CGame.h"

namespace api = sampapi::v037r1;

namespace sx::samp::r1 {

bool ChatReady() {
    return api::RefChat() != nullptr && api::RefInputBox() != nullptr;
}

bool IsConnected() {
    auto* ng = api::RefNetGame();
    return ng && ng->m_nGameState == api::CNetGame::GAME_MODE_CONNECTED;
}

void SendCommand(const char* text) {
    if (auto* input = api::RefInputBox()) input->Send(text);
}

int LocalPlayerId() {
    auto* ng = api::RefNetGame();
    if (!ng) return -1;
    auto* pool = ng->GetPlayerPool();
    return pool ? pool->m_localInfo.m_nId : -1;
}

CPed* PlayerPed(int playerId) {
    if (playerId == LocalPlayerId()) return FindPlayerPed();
    auto* ng = api::RefNetGame();
    if (!ng || playerId < 0 || playerId >= api::CPlayerPool::MAX_PLAYERS) return nullptr;
    auto* pool = ng->GetPlayerPool();
    if (!pool || !pool->IsConnected(static_cast<sampapi::ID>(playerId))) return nullptr;
    auto* remote = pool->GetPlayer(static_cast<sampapi::ID>(playerId));
    if (!remote || !remote->m_pPed) return nullptr;
    return remote->m_pPed->m_pGamePed;
}

CVehicle* Vehicle(int vehicleId) {
    auto* ng = api::RefNetGame();
    if (!ng || vehicleId < 0 || vehicleId >= api::CVehiclePool::MAX_VEHICLES) return nullptr;
    auto* pool = ng->GetVehiclePool();
    if (!pool || !pool->m_bNotEmpty[vehicleId]) return nullptr;
    return pool->m_pGameObject[vehicleId];
}

CObject* Object(int objectId) {
    auto* ng = api::RefNetGame();
    if (!ng || objectId < 0 || objectId >= api::CObjectPool::MAX_OBJECTS) return nullptr;
    auto* pool = ng->GetObjectPool();
    if (!pool || !pool->m_bNotEmpty[objectId] || !pool->m_pObject[objectId]) return nullptr;
    return reinterpret_cast<CObject*>(pool->m_pObject[objectId]->m_pGameEntity);
}

void SetCursor(bool show) {
    if (auto* game = api::RefGame()) game->SetCursorMode(show ? 2 : 0, show ? FALSE : TRUE);
}

}
