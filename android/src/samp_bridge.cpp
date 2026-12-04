#include "samp_bridge.h"
#include "aml.h"
#include "util.h"

#include <cstdint>
#include <cstdlib>
#include <string>

namespace sx::samp {

namespace {

enum class ChatArgs { ThisText, ThisColorText, ThisTextColor, Text };
enum class SendArgs { ThisText, Text };

ChatFilter g_filter = nullptr;
ChatArgs g_chatArgs = ChatArgs::ThisText;
SendArgs g_sendArgs = SendArgs::ThisText;
uintptr_t g_sendFn = 0;
uintptr_t g_sendThis = 0;
bool g_hooked = false;
bool g_sawChat = false;
bool g_warned = false;
uint32_t g_firstTry = 0;

void* g_origChat = nullptr;

bool Filter(const char* text) {
    g_sawChat = true;
    return g_filter && text && g_filter(text);
}

void HookThisText(void* self, const char* text) {
    if (Filter(text)) return;
    reinterpret_cast<void (*)(void*, const char*)>(g_origChat)(self, text);
}

void HookThisColorText(void* self, uint32_t color, const char* text) {
    if (Filter(text)) return;
    reinterpret_cast<void (*)(void*, uint32_t, const char*)>(g_origChat)(self, color, text);
}

void HookThisTextColor(void* self, const char* text, uint32_t color) {
    if (Filter(text)) return;
    reinterpret_cast<void (*)(void*, const char*, uint32_t)>(g_origChat)(self, text, color);
}

void HookText(const char* text) {
    if (Filter(text)) return;
    reinterpret_cast<void (*)(const char*)>(g_origChat)(text);
}

uintptr_t Resolve(const std::string& lib, const char* symKey, const char* offKey) {
    std::string sym = aml::CfgString("samp", symKey, "");
    if (!sym.empty()) {
        if (uintptr_t a = aml::Sym(lib.c_str(), sym.c_str())) return a;
    }
    std::string off = aml::CfgString("samp", offKey, "0");
    uintptr_t offset = static_cast<uintptr_t>(std::strtoul(off.c_str(), nullptr, 16));
    if (!offset) return 0;
    uintptr_t base = aml::LibBase(lib.c_str());
    return base ? base + offset : 0;
}

ChatArgs ParseChatArgs(const std::string& s) {
    if (s == "this_color_text") return ChatArgs::ThisColorText;
    if (s == "this_text_color") return ChatArgs::ThisTextColor;
    if (s == "text") return ChatArgs::Text;
    return ChatArgs::ThisText;
}

void* ChatHookFn(ChatArgs a) {
    switch (a) {
    case ChatArgs::ThisColorText: return reinterpret_cast<void*>(&HookThisColorText);
    case ChatArgs::ThisTextColor: return reinterpret_cast<void*>(&HookThisTextColor);
    case ChatArgs::Text: return reinterpret_cast<void*>(&HookText);
    default: return reinterpret_cast<void*>(&HookThisText);
    }
}

}

bool Init(ChatFilter filter) {
    if (g_hooked) return true;
    if (!g_firstTry) g_firstTry = Ticks();
    std::string lib = aml::CfgString("samp", "library", "libsamp.so");
    if (!aml::LibBase(lib.c_str())) return false;

    uintptr_t chat = Resolve(lib, "chat_symbol", "chat_offset");
    g_sendFn = Resolve(lib, "send_symbol", "send_offset");
    g_sendThis = Resolve(lib, "send_this_symbol", "send_this_offset");
    g_chatArgs = ParseChatArgs(aml::CfgString("samp", "chat_args", "this_text"));
    g_sendArgs = aml::CfgString("samp", "send_args", "this_text") == "text" ? SendArgs::Text : SendArgs::ThisText;

    if (!chat || !g_sendFn) {
        if (!g_warned && Ticks() - g_firstTry > 10000) {
            g_warned = true;
            Log("%s found but chat/send addresses are not configured, see sampx.ini", lib.c_str());
        }
        return false;
    }

    g_filter = filter;
    g_hooked = aml::Hook(chat, ChatHookFn(g_chatArgs), &g_origChat);
    Log("samp bridge %s (%s, chat 0x%X, send 0x%X)", g_hooked ? "ready" : "failed", lib.c_str(), static_cast<unsigned>(chat), static_cast<unsigned>(g_sendFn));
    return g_hooked;
}

bool IsConnected() {
    return g_hooked && g_sawChat;
}

void SendCommand(const char* text) {
    if (!g_sendFn) return;
    if (g_sendArgs == SendArgs::Text) {
        reinterpret_cast<void (*)(const char*)>(g_sendFn)(text);
        return;
    }
    void* self = g_sendThis ? *reinterpret_cast<void**>(g_sendThis) : nullptr;
    if (!self) return;
    reinterpret_cast<void (*)(void*, const char*)>(g_sendFn)(self, text);
}

}
