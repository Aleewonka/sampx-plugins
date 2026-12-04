#include "util.h"

#include <windows.h>

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <mutex>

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

uint32_t ToRGBA(const std::string& s, uint32_t def) {
    if (s.empty()) return def;
    const char* p = s.c_str();
    if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) p += 2;
    char* end = nullptr;
    unsigned long v = std::strtoul(p, &end, 16);
    if (end == p) return def;
    if (end - p == 6) v = (v << 8) | 0xFF;
    return static_cast<uint32_t>(v);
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

const std::string& GameDir() {
    static std::string dir = [] {
        char buf[MAX_PATH]{};
        GetModuleFileNameA(nullptr, buf, MAX_PATH);
        std::string p(buf);
        size_t slash = p.find_last_of("\\/");
        return slash == std::string::npos ? std::string(".") : p.substr(0, slash);
    }();
    return dir;
}

const std::string& CacheDir() {
    static std::string dir = [] {
        std::string d = GameDir() + "\\sampx_cache";
        CreateDirectoryA(d.c_str(), nullptr);
        return d;
    }();
    return dir;
}

void Log(const char* fmt, ...) {
    static std::mutex mtx;
    std::lock_guard lock(mtx);
    static FILE* f = std::fopen((GameDir() + "\\sampx.log").c_str(), "w");
    if (!f) return;
    SYSTEMTIME t;
    GetLocalTime(&t);
    std::fprintf(f, "[%02d:%02d:%02d] ", t.wHour, t.wMinute, t.wSecond);
    va_list ap;
    va_start(ap, fmt);
    std::vfprintf(f, fmt, ap);
    va_end(ap);
    std::fputc('\n', f);
    std::fflush(f);
}

}
