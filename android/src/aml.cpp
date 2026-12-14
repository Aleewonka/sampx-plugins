#include "aml.h"

#include <mod/amlmod.h>
#include <mod/config.h>

#include <cstdlib>
#include <string>
#include <unordered_map>

MYMODCFG(net.aufaaaq.sampx, SAMPX, 1.0, AufaaaQ)

namespace sx::aml {

uintptr_t LibBase(const char* lib) {
    return ::aml->GetLib(lib);
}

uintptr_t Sym(const char* lib, const char* name) {
    static std::unordered_map<std::string, void*> handles;
    auto it = handles.find(lib);
    void* handle;
    if (it != handles.end()) {
        handle = it->second;
    } else {
        handle = ::aml->GetLibHandle(lib);
        if (handle) handles.emplace(lib, handle);
    }
    return handle ? ::aml->GetSym(handle, name) : 0;
}

bool Hook(uintptr_t target, void* fn, void** original) {
    if (!target) return false;
    ::aml->Hook(reinterpret_cast<void*>(target), fn, original);
    return true;
}

void Unprotect(uintptr_t addr, size_t len) {
    ::aml->Unprot(addr, len);
}

std::string DataDir() {
    const char* p = ::aml->GetAndroidDataPath();
    return p ? std::string(p) : std::string("/sdcard");
}

namespace {

ConfigEntry* Entry(const char* section, const char* key, const char* defString, int defInt, bool isInt) {
    static std::unordered_map<std::string, ConfigEntry*> entries;
    std::string id = std::string(section) + "/" + key;
    auto it = entries.find(id);
    if (it != entries.end()) return it->second;
    ConfigEntry* e = isInt ? cfg->Bind(key, defInt, section) : cfg->Bind(key, defString, section);
    if (e) entries.emplace(id, e);
    return e;
}

}

std::string CfgString(const char* section, const char* key, const char* def) {
    ConfigEntry* e = Entry(section, key, def, 0, false);
    const char* v = e ? e->GetString() : nullptr;
    return v ? std::string(v) : std::string(def);
}

int CfgInt(const char* section, const char* key, int def) {
    ConfigEntry* e = Entry(section, key, nullptr, def, true);
    return e ? e->GetInt() : def;
}

}
