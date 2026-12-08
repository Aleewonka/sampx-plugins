#include "aml.h"
#include "resa.h"
#include "resa_hook.h"

#include <dlfcn.h>
#include <elf.h>
#include <link.h>
#include <sys/mman.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>

namespace sx::resa {

namespace {

std::string g_dataDir = "/sdcard";
std::string g_configPath;
std::map<std::string, std::string> g_cfg;
bool g_cfgLoaded = false;

std::string Trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return {};
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

void LoadConfig() {
    if (g_cfgLoaded) return;
    g_cfgLoaded = true;
    std::string path = g_configPath.empty() ? g_dataDir + "/sampx.ini" : g_configPath;
    FILE* f = std::fopen(path.c_str(), "r");
    if (!f) return;
    char line[512];
    std::string section;
    while (std::fgets(line, sizeof(line), f)) {
        std::string s = Trim(line);
        if (s.empty() || s[0] == ';' || s[0] == '#') continue;
        if (s.front() == '[' && s.back() == ']') {
            section = Trim(s.substr(1, s.size() - 2));
            continue;
        }
        size_t eq = s.find('=');
        if (eq == std::string::npos) continue;
        g_cfg[section + "." + Trim(s.substr(0, eq))] = Trim(s.substr(eq + 1));
    }
    std::fclose(f);
}

}

void SetPaths(const char* dataDir, const char* configPath) {
    if (dataDir && *dataDir) g_dataDir = dataDir;
    if (configPath && *configPath) g_configPath = configPath;
    g_cfgLoaded = false;
    g_cfg.clear();
}

}

namespace sx::aml {

namespace {

struct LibInfo {
    uintptr_t base = 0;
    const ElfW(Phdr)* phdr = nullptr;
    int phnum = 0;
};

struct FindCtx {
    const char* name;
    LibInfo* out;
};

bool NameMatches(const char* path, const char* name) {
    if (!path || !*path) return false;
    const char* slash = std::strrchr(path, '/');
    const char* base = slash ? slash + 1 : path;
    return std::strcmp(base, name) == 0;
}

bool FindLib(const char* name, LibInfo& out) {
    FindCtx ctx{name, &out};
    dl_iterate_phdr([](dl_phdr_info* info, size_t, void* p) -> int {
        auto* c = static_cast<FindCtx*>(p);
        if (!NameMatches(info->dlpi_name, c->name)) return 0;
        c->out->base = info->dlpi_addr;
        c->out->phdr = info->dlpi_phdr;
        c->out->phnum = info->dlpi_phnum;
        return 1;
    }, &ctx);
    return out.base != 0;
}

uint32_t GnuHash(const char* s) {
    uint32_t h = 5381;
    for (auto* p = reinterpret_cast<const unsigned char*>(s); *p; ++p) h = h * 33 + *p;
    return h;
}

uint32_t ElfHash(const char* s) {
    uint32_t h = 0;
    for (auto* p = reinterpret_cast<const unsigned char*>(s); *p; ++p) {
        h = (h << 4) + *p;
        uint32_t g = h & 0xF0000000;
        if (g) h ^= g >> 24;
        h &= ~g;
    }
    return h;
}

uintptr_t ElfLookup(const LibInfo& lib, const char* name) {
    const ElfW(Dyn)* dyn = nullptr;
    for (int i = 0; i < lib.phnum; ++i)
        if (lib.phdr[i].p_type == PT_DYNAMIC) dyn = reinterpret_cast<const ElfW(Dyn)*>(lib.base + lib.phdr[i].p_vaddr);
    if (!dyn) return 0;
    auto fix = [&](uintptr_t p) { return p < lib.base ? lib.base + p : p; };
    const ElfW(Sym)* symtab = nullptr;
    const char* strtab = nullptr;
    const uint32_t* hash = nullptr;
    const uint32_t* gnu = nullptr;
    for (const ElfW(Dyn)* d = dyn; d->d_tag != DT_NULL; ++d) {
        switch (d->d_tag) {
        case DT_SYMTAB: symtab = reinterpret_cast<const ElfW(Sym)*>(fix(d->d_un.d_ptr)); break;
        case DT_STRTAB: strtab = reinterpret_cast<const char*>(fix(d->d_un.d_ptr)); break;
        case DT_HASH: hash = reinterpret_cast<const uint32_t*>(fix(d->d_un.d_ptr)); break;
        case DT_GNU_HASH: gnu = reinterpret_cast<const uint32_t*>(fix(d->d_un.d_ptr)); break;
        default: break;
        }
    }
    if (!symtab || !strtab) return 0;
    auto hit = [&](uint32_t idx) -> uintptr_t {
        const ElfW(Sym)& s = symtab[idx];
        if (s.st_shndx == SHN_UNDEF || !s.st_value) return 0;
        return std::strcmp(strtab + s.st_name, name) == 0 ? lib.base + s.st_value : 0;
    };
    if (gnu) {
        uint32_t nbuckets = gnu[0], symoffset = gnu[1], bloomSize = gnu[2];
        auto* bloom = reinterpret_cast<const ElfW(Addr)*>(gnu + 4);
        auto* buckets = reinterpret_cast<const uint32_t*>(bloom + bloomSize);
        const uint32_t* chain = buckets + nbuckets;
        uint32_t h = GnuHash(name);
        uint32_t idx = nbuckets ? buckets[h % nbuckets] : 0;
        if (idx < symoffset) return 0;
        for (;; ++idx) {
            uint32_t ch = chain[idx - symoffset];
            if ((h | 1) == (ch | 1))
                if (uintptr_t a = hit(idx)) return a;
            if (ch & 1) break;
        }
        return 0;
    }
    if (hash) {
        uint32_t nbucket = hash[0];
        const uint32_t* bucket = hash + 2;
        const uint32_t* chain = bucket + nbucket;
        for (uint32_t i = bucket[ElfHash(name) % nbucket]; i; i = chain[i])
            if (uintptr_t a = hit(i)) return a;
    }
    return 0;
}

}

uintptr_t LibBase(const char* lib) {
    LibInfo info;
    return FindLib(lib, info) ? info.base : 0;
}

uintptr_t Sym(const char* lib, const char* name) {
    LibInfo info;
    if (!FindLib(lib, info)) return 0;
    if (void* h = dlopen(lib, RTLD_NOW | RTLD_NOLOAD)) {
        void* p = dlsym(h, name);
        dlclose(h);
        if (p) return reinterpret_cast<uintptr_t>(p);
    }
    return ElfLookup(info, name);
}

bool Hook(uintptr_t target, void* fn, void** original) {
    return resa::InlineHook(target, fn, original);
}

void Unprotect(uintptr_t addr, size_t len) {
    long page = sysconf(_SC_PAGESIZE);
    uintptr_t start = addr & ~static_cast<uintptr_t>(page - 1);
    uintptr_t end = (addr + len + page - 1) & ~static_cast<uintptr_t>(page - 1);
    mprotect(reinterpret_cast<void*>(start), end - start, PROT_READ | PROT_WRITE | PROT_EXEC);
}

std::string DataDir() {
    return resa::g_dataDir;
}

std::string CfgString(const char* section, const char* key, const char* def) {
    resa::LoadConfig();
    auto it = resa::g_cfg.find(std::string(section) + "." + key);
    return it == resa::g_cfg.end() ? std::string(def) : it->second;
}

int CfgInt(const char* section, const char* key, int def) {
    std::string v = CfgString(section, key, "");
    if (v.empty()) return def;
    char* end = nullptr;
    bool hex = v.size() > 2 && v[0] == '0' && (v[1] == 'x' || v[1] == 'X');
    long n = std::strtol(v.c_str(), &end, hex ? 16 : 10);
    return end == v.c_str() ? def : static_cast<int>(n);
}

}
