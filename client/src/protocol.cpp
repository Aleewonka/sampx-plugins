#include "protocol.h"
#include "samp_bridge.h"

#include <windows.h>

#include <cstring>
#include <deque>
#include <unordered_map>
#include <vector>

namespace sx::net {

namespace {

constexpr const char* kPrefix = "#SX:";
constexpr size_t kPrefixLen = 4;
constexpr size_t kMaxFrame = 4096;
constexpr DWORD kHelloInterval = 2000;
constexpr int kHelloAttempts = 15;
constexpr DWORD kSendInterval = 120;

std::unordered_map<std::string, Handler> g_handlers;
std::vector<ResetHandler> g_resetHandlers;
std::string g_frame;
std::deque<std::string> g_inbox;
std::deque<std::string> g_outbox;
bool g_connected = false;
bool g_active = false;
int g_helloSent = 0;
DWORD g_lastHello = 0;
DWORD g_lastSend = 0;

void ResetSession() {
    g_frame.clear();
    g_inbox.clear();
    g_outbox.clear();
    g_active = false;
    g_helloSent = 0;
    g_lastHello = 0;
    for (auto& h : g_resetHandlers) h();
}

void Dispatch(const std::string& line) {
    Args args = Split(line, '|');
    if (args.empty()) return;
    std::string cmd = args.front();
    args.erase(args.begin());
    if (cmd == "ack") {
        g_active = true;
        Log("session active (server proto %s)", Arg(args, 0).c_str());
    }
    if (!g_active) return;
    auto it = g_handlers.find(cmd);
    if (it != g_handlers.end()) it->second(args);
}

void SendHello() {
    std::string caps = "skin,veh,obj,tcyc,wsnd,vsnd,fx,sfx,ui,anim,ifp";
    std::string line = "hello|" + std::to_string(kProtocolVersion) + "|" + samp::VersionName() + "|" + caps;
    g_outbox.push_front(line);
}

}

void On(const std::string& command, Handler handler) {
    g_handlers[command] = std::move(handler);
}

void OnReset(ResetHandler handler) {
    g_resetHandlers.push_back(std::move(handler));
}

bool FilterChat(uint32_t, const char* text) {
    if (std::strncmp(text, kPrefix, kPrefixLen) != 0) return false;
    const char* body = text + kPrefixLen;
    char mode = *body;
    if (mode != '>' && mode != '.') return true;
    g_frame.append(body + 1);
    if (g_frame.size() > kMaxFrame) {
        g_frame.clear();
        return true;
    }
    if (mode == '.') {
        if (g_active && g_frame.rfind("vset|", 0) == 0) Dispatch(g_frame);
        else g_inbox.push_back(std::move(g_frame));
        g_frame.clear();
    }
    return true;
}

void Send(const std::string& line) {
    if (g_active) g_outbox.push_back(line);
}

void Process() {
    bool connected = samp::IsConnected();
    if (connected != g_connected) {
        g_connected = connected;
        ResetSession();
    }
    if (!connected) return;

    while (!g_inbox.empty()) {
        std::string line = std::move(g_inbox.front());
        g_inbox.pop_front();
        Dispatch(line);
    }

    DWORD now = GetTickCount();
    if (!g_active && g_helloSent < kHelloAttempts && now - g_lastHello >= kHelloInterval) {
        g_lastHello = now;
        ++g_helloSent;
        SendHello();
    }

    if (!g_outbox.empty() && now - g_lastSend >= kSendInterval) {
        g_lastSend = now;
        std::string cmd = "/sx " + g_outbox.front();
        g_outbox.pop_front();
        if (cmd.size() > 127) cmd.resize(127);
        samp::SendCommand(cmd.c_str());
    }
}

bool Active() {
    return g_active;
}

}
