#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace sx {

using Args = std::vector<std::string>;

Args Split(const std::string& s, char sep);
int ToInt(const std::string& s, int def = 0);
float ToFloat(const std::string& s, float def = 0.0f);
uint32_t ToRGBA(const std::string& s, uint32_t def = 0xFFFFFFFF);
bool IsSafeName(const std::string& s);
bool HasAllowedExtension(const std::string& s);

const std::string& GameDir();
const std::string& CacheDir();

void Log(const char* fmt, ...);

inline const std::string& Arg(const Args& a, size_t i) {
    static const std::string empty;
    return i < a.size() ? a[i] : empty;
}

}
