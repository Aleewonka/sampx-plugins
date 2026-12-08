#include "util.h"
#include "aml.h"

#include <android/log.h>
#include <link.h>
#include <pthread.h>
#include <sys/stat.h>

#include <algorithm>
#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <memory>
#include <mutex>
#include <set>

namespace sx {

Args Split(const std::string& s, char sep) {
    Args out;
    size_t start = 0;
    while (true) {
        size_t pos = s.find(sep, start);
        if (pos == std::string::npos) {
            out.emplace_back(s.substr(start));
            break;
        }
        out.emplace_back(s.substr(start, pos - start));
        start = pos + 1;
    }
    return out;
}

int ToInt(const std::string& s, int def) {
    if (s.empty()) return def;
    char* end = nullptr;
    long v = std::strtol(s.c_str(), &end, 10);
    return end == s.c_str() ? def : static_cast<int>(v);
}

float ToFloat(const std::string& s, float def) {
    if (s.empty()) return def;
    char* end = nullptr;
    float v = std::strtof(s.c_str(), &end);
    return end == s.c_str() ? def : v;
}

bool IsSafeName(const std::string& s) {
    if (s.empty() || s.size() > 64 || s[0] == '.') return false;
    return std::all_of(s.begin(), s.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.';
    });
}

bool HasAllowedExtension(const std::string& s) {
    static const char* allowed[] = {".dff", ".txd", ".col", ".ifp", ".dat", ".wav", ".mp3", ".ogg"};
    size_t dot = s.rfind('.');
    if (dot == std::string::npos) return false;
    std::string ext = s.substr(dot);
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    for (const char* a : allowed)
        if (ext == a) return true;
    return false;
}

namespace {

enum class AssetKind { Other, Rw, Col };

AssetKind KindOf(const std::string& name) {
    size_t dot = name.rfind('.');
    if (dot == std::string::npos) return AssetKind::Other;
    std::string ext = name.substr(dot);
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (ext == ".dff" || ext == ".txd") return AssetKind::Rw;
    if (ext == ".col") return AssetKind::Col;
    return AssetKind::Other;
}

bool LooksLikeRwVersion(uint32_t v) {
    uint32_t version = (v & 0xFFFF0000) ? ((((v >> 14) & 0x3FF00) + 0x30000) | ((v >> 16) & 0x3F)) : v << 8;
    return version >= 0x30000 && version <= 0x37FFF;
}

template <typename Read>
bool EntriesComplete(AssetKind kind, size_t size, Read read) {
    if (kind == AssetKind::Other) return true;
    const size_t header = kind == AssetKind::Rw ? 12 : 8;
    unsigned char h[12];
    for (size_t at = 0; size - at >= header;) {
        if (!read(at, h, header)) return true;
        uint32_t len = 0;
        std::memcpy(&len, h + 4, 4);
        if (kind == AssetKind::Rw) {
            uint32_t version = 0;
            std::memcpy(&version, h + 8, 4);
            if (!LooksLikeRwVersion(version)) break;
        } else if (std::memcmp(h, "COL", 3) != 0 || !(h[3] == 'L' || (h[3] >= '2' && h[3] <= '4'))) {
            break;
        }
        if (len > size - at - header) return false;
        at += header + len;
    }
    return true;
}

}

bool AssetDataComplete(const std::string& name, const unsigned char* data, size_t size) {
    return EntriesComplete(KindOf(name), size, [&](size_t at, unsigned char* out, size_t n) {
        std::memcpy(out, data + at, n);
        return true;
    });
}

bool AssetFileComplete(const std::string& path, const std::string& name) {
    AssetKind kind = KindOf(name);
    if (kind == AssetKind::Other) return true;
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    std::fseek(f, 0, SEEK_END);
    long size = std::ftell(f);
    bool complete = size >= 0 && EntriesComplete(kind, static_cast<size_t>(size), [&](size_t at, unsigned char* out, size_t n) {
        return std::fseek(f, static_cast<long>(at), SEEK_SET) == 0 && std::fread(out, 1, n, f) == n;
    });
    std::fclose(f);
    return complete;
}

const std::string& GameDir() {
    static std::string dir = aml::DataDir();
    return dir;
}

const std::string& CacheDir() {
    static std::string dir = [] {
        std::string d = GameDir() + "/sampx_cache";
        mkdir(d.c_str(), 0755);
        return d;
    }();
    return dir;
}

uint32_t Ticks() {
    timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<uint32_t>(ts.tv_sec * 1000ull + ts.tv_nsec / 1000000ull);
}

void Log(const char* fmt, ...) {
    static std::mutex mtx;
    std::lock_guard<std::mutex> lock(mtx);
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    __android_log_write(ANDROID_LOG_INFO, "SAMPX", buf);
    static FILE* f = std::fopen((GameDir() + "/sampx.log").c_str(), "w");
    if (!f) return;
    time_t now = time(nullptr);
    tm t{};
    localtime_r(&now, &t);
    std::fprintf(f, "[%02d:%02d:%02d] %s\n", t.tm_hour, t.tm_min, t.tm_sec, buf);
    std::fflush(f);
}

namespace {

void DumpLibrary(const std::string& lib) {
    std::string out = GameDir() + "/sampx_" + lib;
    std::string path;
    if (FILE* maps = std::fopen("/proc/self/maps", "r")) {
        char line[1024];
        while (std::fgets(line, sizeof(line), maps)) {
            const char* p = std::strstr(line, lib.c_str());
            const char* slash = std::strchr(line, '/');
            if (!p || !slash) continue;
            path.assign(slash);
            while (!path.empty() && (path.back() == '\n' || path.back() == ' ')) path.pop_back();
            break;
        }
        std::fclose(maps);
    }
    if (path.size() > 3 && path.compare(path.size() - 3, 3, ".so") == 0) {
        FILE* in = std::fopen(path.c_str(), "rb");
        FILE* f = in ? std::fopen(out.c_str(), "wb") : nullptr;
        if (in && f) {
            char buf[65536];
            size_t n;
            while ((n = std::fread(buf, 1, sizeof(buf), in)) > 0) std::fwrite(buf, 1, n, f);
            std::fclose(in);
            std::fclose(f);
            Log("copied %s to sampx_%s", path.c_str(), lib.c_str());
            return;
        }
        if (in) std::fclose(in);
        if (f) std::fclose(f);
    }
    uintptr_t base = aml::LibBase(lib.c_str());
    if (!base) return;
    auto* eh = reinterpret_cast<const ElfW(Ehdr)*>(base);
    auto* ph = reinterpret_cast<const ElfW(Phdr)*>(base + eh->e_phoff);
    FILE* f = std::fopen(out.c_str(), "wb");
    if (!f) return;
    for (int i = 0; i < eh->e_phnum; ++i) {
        if (ph[i].p_type != PT_LOAD) continue;
        std::fseek(f, static_cast<long>(ph[i].p_vaddr), SEEK_SET);
        std::fwrite(reinterpret_cast<const void*>(base + ph[i].p_vaddr), 1, ph[i].p_filesz, f);
    }
    std::fclose(f);
    Log("dumped %s from memory (%s) to sampx_%s", lib.c_str(), path.c_str(), lib.c_str());
}

}

void DumpLibraryOnce(const char* lib) {
    static std::mutex mtx;
    static std::set<std::string> asked;
    if (!lib || !*lib || aml::CfgInt("debug", "dump_libs", 0) == 0) return;
    {
        std::lock_guard<std::mutex> lock(mtx);
        if (!asked.insert(lib).second) return;
    }
    if (FILE* f = std::fopen((GameDir() + "/sampx_" + lib).c_str(), "rb")) {
        std::fclose(f);
        return;
    }
    auto* name = new std::string(lib);
    pthread_t thread;
    auto run = [](void* p) -> void* {
        std::unique_ptr<std::string> n(static_cast<std::string*>(p));
        DumpLibrary(*n);
        return nullptr;
    };
    if (pthread_create(&thread, nullptr, run, name) == 0) {
        pthread_detach(thread);
    } else {
        delete name;
        Log("could not start a thread to copy %s", lib);
    }
}

}
