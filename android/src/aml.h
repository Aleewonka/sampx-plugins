#pragma once
#include <cstdint>
#include <string>

namespace sx::aml {

uintptr_t LibBase(const char* lib);
uintptr_t Sym(const char* lib, const char* name);
bool Hook(uintptr_t target, void* fn, void** original);
void Unprotect(uintptr_t addr, size_t len);
std::string DataDir();
std::string CfgString(const char* section, const char* key, const char* def);
int CfgInt(const char* section, const char* key, int def);

}
