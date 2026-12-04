#include "util.h"
#include "aml.h"

#include <android/log.h>
#include <sys/stat.h>

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <ctime>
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

}
