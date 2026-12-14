#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace sx {

using Args = std::vector<std::string>;

Args Split(const std::string& s, char sep);
int ToInt(const std::string& s, int def = 0);
float ToFloat(const std::string& s, float def = 0.0f);
bool IsSafeName(const std::string& s);
bool HasAllowedExtension(const std::string& s);

bool AssetDataComplete(const std::string& name, const unsigned char* data, size_t size);
bool AssetFileComplete(const std::string& path, const std::string& name);

const std::string& GameDir();
const std::string& CacheDir();
uint32_t Ticks();

void Log(const char* fmt, ...);

void DumpLibraryOnce(const char* lib);

inline const std::string& Arg(const Args& a, size_t i) {
    static const std::string empty;
    return i < a.size() ? a[i] : empty;
}

}
