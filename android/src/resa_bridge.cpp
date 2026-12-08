#include "resa.h"
#include "samp_bridge.h"
#include "util.h"

#include <deque>
#include <mutex>

namespace sx::samp {

namespace {

ChatFilter g_filter = nullptr;
bool g_connected = false;
std::mutex g_mtx;
std::deque<std::string> g_outgoing;

}

bool Init(ChatFilter filter) {
    if (!g_filter) Log("samp client: resamp (lua bridge)");
    g_filter = filter;
    return true;
}

bool IsConnected() {
    return g_connected;
}

void SendCommand(const char* text) {
    if (!text || !*text) return;
    std::lock_guard<std::mutex> lock(g_mtx);
    if (g_outgoing.size() < 64) g_outgoing.emplace_back(text);
}

}

namespace sx::resa {

void SetConnected(bool connected) {
    if (connected == samp::g_connected) return;
    samp::g_connected = connected;
    Log("samp %s", connected ? "connected" : "disconnected");
    if (!connected) {
        std::lock_guard<std::mutex> lock(samp::g_mtx);
        samp::g_outgoing.clear();
    }
}

bool OnChat(const char* text) {
    return samp::g_filter && text && samp::g_filter(text);
}

bool PopOutgoing(std::string& out) {
    std::lock_guard<std::mutex> lock(samp::g_mtx);
    if (samp::g_outgoing.empty()) return false;
    out = std::move(samp::g_outgoing.front());
    samp::g_outgoing.pop_front();
    return true;
}

}
