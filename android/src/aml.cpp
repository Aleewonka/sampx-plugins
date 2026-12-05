#include "aml.h"

#include <mod/amlmod.h>
#include <mod/config.h>

#include <cstdlib>

MYMODCFG(net.aufaaaq.sampx, SAMPX, 1.0, AufaaaQ)

namespace sx::aml {

uintptr_t LibBase(const char* lib) {
    return ::aml->GetLib(lib);
}

uintptr_t Sym(const char* lib, const char* name) {
    void* handle = ::aml->GetLibHandle(lib);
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

std::string CfgString(const char* section, const char* key, const char* def) {
    return cfg->Bind(key, def, section)->GetString();
}

int CfgInt(const char* section, const char* key, int def) {
    return cfg->Bind(key, def, section)->GetInt();
}

}
