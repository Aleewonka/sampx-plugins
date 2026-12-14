#include "samp_bridge.h"
#include "aml.h"
#include "util.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <link.h>
#include <string>
#include <vector>

namespace sx::samp {

namespace {

enum class ChatArgs { ThisText, ThisColorText, ThisTextColor, Text, RpcClientMessage };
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
uintptr_t g_chatJumpSlot = 0;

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

struct RpcParams {
    const uint8_t* input;
    int bits;
};

void HookRpcClientMessage(RpcParams* p) {
    if (p && p->input && p->bits >= 64) {
        uint32_t len = 0;
        std::memcpy(&len, p->input + 4, sizeof(len));
        if (len < 4096 && 64 + static_cast<uint64_t>(len) * 8 <= static_cast<uint64_t>(p->bits)) {
            std::string text(reinterpret_cast<const char*>(p->input + 8), len);
            if (Filter(text.c_str())) return;
        }
    }
    reinterpret_cast<void (*)(RpcParams*)>(g_origChat)(p);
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
    if (s == "rpc_client_message") return ChatArgs::RpcClientMessage;
    return ChatArgs::ThisText;
}

void* ChatHookFn(ChatArgs a) {
    switch (a) {
    case ChatArgs::ThisColorText: return reinterpret_cast<void*>(&HookThisColorText);
    case ChatArgs::ThisTextColor: return reinterpret_cast<void*>(&HookThisTextColor);
    case ChatArgs::Text: return reinterpret_cast<void*>(&HookText);
    case ChatArgs::RpcClientMessage: return reinterpret_cast<void*>(&HookRpcClientMessage);
    default: return reinterpret_cast<void*>(&HookThisText);
    }
}

struct Preset {
    const char* library;
    const char* name;
    const char* sendSymbol;
    SendArgs sendArgs;
};

constexpr Preset kPresets[] = {
    {"libAlyn_SAMPMOBILE.so", "alyn", "_ZN11SAMPNetwork15SendChatCommandEPKc", SendArgs::Text},
    {"libsamp.so", "james", "", SendArgs::ThisText},
};

const Preset* DetectPreset() {
    for (const auto& p : kPresets)
        if (aml::LibBase(p.library)) return &p;
    return nullptr;
}

struct KnownBuild {
    const char* name;
    const char* library;
    uintptr_t chatOffset;
    uint8_t chatBytes[16];
    ChatArgs chatArgs;
    uintptr_t sendOffset;
    uint8_t sendBytes[16];
    uintptr_t netGameOffset;
};

constexpr KnownBuild kKnownBuilds[] = {
    {"com.sampmobilerp.game (arizona base, armv7)", "libsamp.so",
     0x145F44, {0xF0, 0xB5, 0x03, 0xAF, 0x4D, 0xF8, 0x04, 0x8D, 0xAD, 0xF5, 0x10, 0x7D, 0xD0, 0xE9, 0x00, 0x10},
     ChatArgs::RpcClientMessage,
     0x144460, {0xF0, 0xB5, 0x03, 0xAF, 0x4D, 0xF8, 0x04, 0xBD, 0xCE, 0xB0, 0x04, 0x46, 0xD0, 0xF8, 0x18, 0x02},
     0x23DEF4},
};

bool MatchKnownBuild(const std::string& lib, uintptr_t& chat, uintptr_t& send, uintptr_t& self) {
#if !defined(__arm__)
    return false;
#endif
    constexpr uintptr_t kThumb = 1;
    uintptr_t base = aml::LibBase(lib.c_str());
    if (!base) return false;
    for (const auto& b : kKnownBuilds) {
        if (lib != b.library) continue;
        auto* chatCode = reinterpret_cast<const uint8_t*>(base + b.chatOffset);
        auto* sendCode = reinterpret_cast<const uint8_t*>(base + b.sendOffset);
        static constexpr uint8_t kJump[4] = {0x5F, 0xF8, 0x00, 0xF0};
        auto matches = [&](const uint8_t* code, const uint8_t* want, bool& hooked) {
            hooked = std::memcmp(code, kJump, 4) == 0;
            if (std::memcmp(code + 8, want + 8, 8) != 0) return false;
            return hooked || std::memcmp(code, want, 8) == 0;
        };
        bool chatHooked = false, sendHooked = false;
        bool chatOk = matches(chatCode, b.chatBytes, chatHooked);
        bool sendOk = matches(sendCode, b.sendBytes, sendHooked);
        if (!chatOk || !sendOk) {
            auto hex = [](const uint8_t* p) {
                char buf[64];
                for (int i = 0; i < 16; ++i) std::snprintf(buf + i * 3, 4, "%02X ", p[i]);
                return std::string(buf);
            };
            static bool diffLogged = false;
            if (!diffLogged && (diffLogged = true)) Log("samp build %s not matched (base 0x%X): chat %s[%s] send %s[%s]", b.name, static_cast<unsigned>(base),
                chatOk ? "ok " : "diff ", hex(chatCode).c_str(), sendOk ? "ok " : "diff ", hex(sendCode).c_str());
            continue;
        }
        chat = base + b.chatOffset + kThumb;
        send = base + b.sendOffset + kThumb;
        self = base + b.netGameOffset;
        g_chatArgs = b.chatArgs;
        g_chatJumpSlot = chatHooked ? base + b.chatOffset + 4 : 0;
        Log("samp build: %s%s%s", b.name, chatHooked ? ", chat already hooked by another module" : "",
            sendHooked ? ", send already hooked by another module" : "");
        return true;
    }
    return false;
}

struct ChatCandidate {
    const char* symbol;
    ChatArgs args;
};

struct SendCandidate {
    const char* symbol;
    SendArgs args;
};

constexpr ChatCandidate kChatCandidates[] = {
    {"_ZN11CChatWindow16AddClientMessageEjPc", ChatArgs::ThisColorText},
    {"_ZN11CChatWindow16AddClientMessageEjPKc", ChatArgs::ThisColorText},
    {"_ZN5CChat16AddClientMessageEjPc", ChatArgs::ThisColorText},
    {"_ZN5CChat16AddClientMessageEjPKc", ChatArgs::ThisColorText},
    {"_ZN11CChatWindow16AddClientMessageEPcj", ChatArgs::ThisTextColor},
    {"_ZN11CChatWindow16AddClientMessageEPKcj", ChatArgs::ThisTextColor},
    {"_ZN5CChat16AddClientMessageEPKcj", ChatArgs::ThisTextColor},
};

constexpr SendCandidate kSendCandidates[] = {
    {"_ZN8CNetGame15SendChatCommandEPKc", SendArgs::ThisText},
    {"_ZN8CNetGame15SendChatCommandEPc", SendArgs::ThisText},
    {"_ZN11SAMPNetwork15SendChatCommandEPKc", SendArgs::Text},
};

constexpr const char* kNetGameSymbols[] = {"pNetGame", "g_pNetGame", "_ZL8pNetGame"};

struct Export {
    std::string name;
    uintptr_t addr;
    bool object;
};

std::vector<Export> ScanExports(const std::string& lib) {
    std::vector<Export> out;
    uintptr_t base = aml::LibBase(lib.c_str());
    if (!base) return out;
    auto* eh = reinterpret_cast<const ElfW(Ehdr)*>(base);
    if (std::memcmp(eh->e_ident, ELFMAG, SELFMAG) != 0) return out;
    auto* ph = reinterpret_cast<const ElfW(Phdr)*>(base + eh->e_phoff);
    const ElfW(Dyn)* dyn = nullptr;
    for (int i = 0; i < eh->e_phnum; ++i)
        if (ph[i].p_type == PT_DYNAMIC) dyn = reinterpret_cast<const ElfW(Dyn)*>(base + ph[i].p_vaddr);
    if (!dyn) return out;

    auto fix = [base](uintptr_t p) { return p < base ? p + base : p; };
    const ElfW(Sym)* symtab = nullptr;
    const char* strtab = nullptr;
    const uint32_t* hash = nullptr;
    const uint32_t* gnuHash = nullptr;
    for (const ElfW(Dyn)* d = dyn; d->d_tag != DT_NULL; ++d) {
        switch (d->d_tag) {
        case DT_SYMTAB: symtab = reinterpret_cast<const ElfW(Sym)*>(fix(d->d_un.d_ptr)); break;
        case DT_STRTAB: strtab = reinterpret_cast<const char*>(fix(d->d_un.d_ptr)); break;
        case DT_HASH: hash = reinterpret_cast<const uint32_t*>(fix(d->d_un.d_ptr)); break;
        case DT_GNU_HASH: gnuHash = reinterpret_cast<const uint32_t*>(fix(d->d_un.d_ptr)); break;
        }
    }
    if (!symtab || !strtab) return out;

    uint32_t count = 0;
    if (hash) {
        count = hash[1];
    } else if (gnuHash) {
        uint32_t nbuckets = gnuHash[0], symoffset = gnuHash[1], bloomSize = gnuHash[2];
        auto* buckets = reinterpret_cast<const uint32_t*>(
            reinterpret_cast<const uint8_t*>(gnuHash + 4) + bloomSize * sizeof(ElfW(Addr)));
        const uint32_t* chain = buckets + nbuckets;
        uint32_t last = 0;
        for (uint32_t i = 0; i < nbuckets; ++i)
            if (buckets[i] > last) last = buckets[i];
        if (last >= symoffset) {
            while (!(chain[last - symoffset] & 1)) ++last;
            count = last + 1;
        }
    }
    if (count > 200000) count = 0;

    for (uint32_t i = 1; i < count; ++i) {
        const ElfW(Sym)& s = symtab[i];
        if (!s.st_value || s.st_shndx == SHN_UNDEF) continue;
        int type = ELF_ST_TYPE(s.st_info);
        if (type != STT_FUNC && type != STT_OBJECT) continue;
        out.push_back({strtab + s.st_name, base + s.st_value, type == STT_OBJECT});
    }
    return out;
}

bool EndsWith(const std::string& s, const char* suffix) {
    size_t n = std::strlen(suffix);
    return s.size() >= n && s.compare(s.size() - n, n, suffix) == 0;
}

bool Has(const std::string& s, const char* part) {
    return s.find(part) != std::string::npos;
}

const std::vector<Export>& Exports(const std::string& lib) {
    static std::string scanned;
    static std::vector<Export> cache;
    if (scanned != lib) {
        scanned = lib;
        cache = ScanExports(lib);
        int shown = 0;
        Log("%s: %u exported symbols", lib.c_str(), static_cast<unsigned>(cache.size()));
        if (FILE* f = std::fopen((GameDir() + "/sampx_symbols.txt").c_str(), "w")) {
            uintptr_t base = aml::LibBase(lib.c_str());
            for (const auto& e : cache)
                std::fprintf(f, "%s +0x%X %s\n", e.object ? "obj" : "fn ", static_cast<unsigned>(e.addr - base), e.name.c_str());
            std::fclose(f);
            Log("full symbol list written to sampx_symbols.txt");
        }
        DumpLibraryOnce(lib.c_str());
        for (const auto& e : cache) {
            if (shown >= 60) break;
            if (Has(e.name, "Chat") || Has(e.name, "Command") || Has(e.name, "NetGame") || Has(e.name, "ClientMessage")) {
                Log("  %s %s +0x%X", e.object ? "obj" : "fn ", e.name.c_str(), static_cast<unsigned>(e.addr - aml::LibBase(lib.c_str())));
                ++shown;
            }
        }
    }
    return cache;
}

uintptr_t FindChat(const std::string& lib, ChatArgs& args) {
    for (const auto& c : kChatCandidates) {
        if (uintptr_t a = aml::Sym(lib.c_str(), c.symbol)) {
            args = c.args;
            return a;
        }
    }
    for (const auto& e : Exports(lib)) {
        if (e.object || !Has(e.name, "AddClientMessage")) continue;
        if (EndsWith(e.name, "EjPc") || EndsWith(e.name, "EjPKc")) { args = ChatArgs::ThisColorText; }
        else if (EndsWith(e.name, "EPcj") || EndsWith(e.name, "EPKcj")) { args = ChatArgs::ThisTextColor; }
        else continue;
        Log("samp chat: %s", e.name.c_str());
        return e.addr;
    }
    return 0;
}

uintptr_t FindNetGame(const std::string& lib) {
    for (const char* g : kNetGameSymbols)
        if (uintptr_t a = aml::Sym(lib.c_str(), g)) return a;
    for (const auto& e : Exports(lib))
        if (e.object && Has(e.name, "NetGame")) return e.addr;
    return 0;
}

uintptr_t FindSend(const std::string& lib, SendArgs& args, uintptr_t& self) {
    for (const auto& c : kSendCandidates) {
        uintptr_t a = aml::Sym(lib.c_str(), c.symbol);
        if (!a) continue;
        if (c.args == SendArgs::ThisText) {
            self = FindNetGame(lib);
            if (!self) continue;
        }
        args = c.args;
        return a;
    }
    for (const auto& e : Exports(lib)) {
        if (e.object || !(Has(e.name, "SendChatCommand") || Has(e.name, "SendCommand"))) continue;
        if (!EndsWith(e.name, "EPKc") && !EndsWith(e.name, "EPc")) continue;
        self = Has(e.name, "NetGame") ? FindNetGame(lib) : 0;
        args = self ? SendArgs::ThisText : SendArgs::Text;
        Log("samp send: %s (%s)", e.name.c_str(), self ? "this_text" : "text");
        return e.addr;
    }
    return 0;
}

}

bool Init(ChatFilter filter) {
    if (g_hooked) return true;
    if (g_warned) return false;
    static uint32_t lastTry = 0;
    uint32_t now = Ticks();
    if (lastTry && now - lastTry < 2000) return false;
    lastTry = now;
    if (!g_firstTry) g_firstTry = now;
    std::string lib = aml::CfgString("samp", "library", "auto");
    const Preset* preset = nullptr;
    if (lib.empty() || lib == "auto") {
        preset = DetectPreset();
        if (!preset) return false;
        lib = preset->library;
    }
    if (!aml::LibBase(lib.c_str())) return false;

    uintptr_t chat = Resolve(lib, "chat_symbol", "chat_offset");
    g_sendFn = Resolve(lib, "send_symbol", "send_offset");
    g_sendThis = Resolve(lib, "send_this_symbol", "send_this_offset");
    g_chatArgs = ParseChatArgs(aml::CfgString("samp", "chat_args", "this_text"));
    std::string sendArgs = aml::CfgString("samp", "send_args", "auto");
    g_sendArgs = sendArgs == "text" ? SendArgs::Text : SendArgs::ThisText;
    if (!g_sendFn && preset && preset->sendSymbol[0]) {
        g_sendFn = aml::Sym(lib.c_str(), preset->sendSymbol);
        if (sendArgs == "auto") g_sendArgs = preset->sendArgs;
    }
    bool chatSet = !aml::CfgString("samp", "chat_symbol", "").empty() || aml::CfgString("samp", "chat_offset", "0") != "0";
    static bool lookupLogged = false;
    if (!lookupLogged && (lookupLogged = true)) Log("samp lookup: chat %s, send %s, ini chat %s", chat ? "set" : "none", g_sendFn ? "set" : "none", chatSet ? "set" : "empty");
    if (!chat && !g_sendFn && !chatSet) {
        uintptr_t knownThis = 0;
        if (MatchKnownBuild(lib, chat, g_sendFn, knownThis)) {
            g_sendArgs = SendArgs::ThisText;
            if (!g_sendThis) g_sendThis = knownThis;
        }
    }
    if (!chat && !chatSet) chat = FindChat(lib, g_chatArgs);
    if (!g_sendFn) {
        SendArgs autoArgs = g_sendArgs;
        uintptr_t autoThis = 0;
        if ((g_sendFn = FindSend(lib, autoArgs, autoThis))) {
            if (sendArgs == "auto") g_sendArgs = autoArgs;
            if (!g_sendThis) g_sendThis = autoThis;
        }
    }
    static bool logged = false;
    if (!logged) {
        logged = true;
        Log("samp client: %s (%s)", preset ? preset->name : "custom", lib.c_str());
    }

    if (!chat || !g_sendFn) {
        if (!g_warned && Ticks() - g_firstTry > 10000) {
            g_warned = true;
            Log("%s found but chat/send addresses are not configured, see sampx.ini (chat %s, send %s)", lib.c_str(), chat ? "ok" : "missing", g_sendFn ? "ok" : "missing");
        }
        return false;
    }

    g_filter = filter;
    if (g_chatJumpSlot) {
        auto* slot = reinterpret_cast<uint32_t*>(g_chatJumpSlot);
        g_origChat = reinterpret_cast<void*>(static_cast<uintptr_t>(*slot));
        aml::Unprotect(g_chatJumpSlot, sizeof(uint32_t));
        *slot = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(ChatHookFn(g_chatArgs)));
        __builtin___clear_cache(reinterpret_cast<char*>(slot), reinterpret_cast<char*>(slot + 1));
        g_hooked = true;
    } else {
        g_hooked = aml::Hook(chat, ChatHookFn(g_chatArgs), &g_origChat);
    }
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
