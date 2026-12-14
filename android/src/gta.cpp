#include "gta.h"
#include "aml.h"
#include "util.h"

#include <elf.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>

namespace sx::gta {

Api api;
Layout layout;

namespace {

constexpr const char* kLib = "libGTASA.so";
constexpr int kFirstVehicle = 400;
constexpr int kVehicleCount = 212;
int g_missing = 0;
bool g_entModelForced = false;

template <typename T>
void Bind(T& out, const std::string& name, bool required = true) {
    out = reinterpret_cast<T>(Sym(name));
    if (!out && required) {
        ++g_missing;
        Log("libGTASA: missing %s", name.c_str());
    }
}

template <typename T>
void BindAny(T& out, std::initializer_list<std::string> names) {
    for (const auto& n : names) {
        out = reinterpret_cast<T>(Sym(n));
        if (out) return;
    }
    ++g_missing;
    Log("libGTASA: missing %s", names.begin()->c_str());
}

bool InLibrary(uintptr_t addr, size_t len) {
#if defined(__LP64__)
    using Ehdr = Elf64_Ehdr;
    using Phdr = Elf64_Phdr;
#else
    using Ehdr = Elf32_Ehdr;
    using Phdr = Elf32_Phdr;
#endif
    uintptr_t base = aml::LibBase(kLib);
    if (!base || addr < base || !len) return false;
    auto* eh = reinterpret_cast<const Ehdr*>(base);
    if (std::memcmp(eh->e_ident, ELFMAG, SELFMAG) != 0) return false;
    auto* ph = reinterpret_cast<const Phdr*>(base + eh->e_phoff);
    for (int i = 0; i < eh->e_phnum; ++i) {
        if (ph[i].p_type != PT_LOAD || !(ph[i].p_flags & PF_R)) continue;
        uintptr_t start = base + ph[i].p_vaddr, end = start + ph[i].p_memsz;
        if (addr >= start && addr < end && len <= end - addr) return true;
    }
    return false;
}

struct ThisAccess {
    bool store;
    int size;
    int offset;
    bool valueIsArg1;
};

#if defined(__arm__)

std::vector<ThisAccess> ThisAccesses(uintptr_t fn, int maxHalfwords = 48) {
    std::vector<ThisAccess> out;
    if (!(fn & 1)) return out;
    auto* p = reinterpret_cast<const uint16_t*>(fn & ~static_cast<uintptr_t>(1));
    uint32_t self = 1u << 0;
    uint32_t arg1 = 1u << 1;
    auto copy = [&](int rd, int rm) {
        self = (self & ~(1u << rd)) | (((self >> rm) & 1) << rd);
        arg1 = (arg1 & ~(1u << rd)) | (((arg1 >> rm) & 1) << rd);
    };
    auto clobber = [&](uint32_t regs) {
        self &= ~regs;
        arg1 &= ~regs;
    };
    for (int i = 0; i < maxHalfwords; ++i) {
        uint16_t h = p[i];
        bool wide = (h & 0xE000) == 0xE000 && (h & 0x1800) != 0;
        if (!wide) {
            if ((h & 0xFF87) == 0x4700 || (h & 0xFF00) == 0xBD00 || (h & 0xF800) == 0xE000) break;
            if ((h & 0xFF87) == 0x4780) { clobber(0xFu); continue; }
            if ((h & 0xFF00) == 0x4600) { copy((h & 7) | ((h >> 4) & 8), (h >> 3) & 0xF); continue; }
            if ((h & 0xFFC0) == 0x0000) { copy(h & 7, (h >> 3) & 7); continue; }
            int top = h & 0xF800;
            bool half = top == 0x8000 || top == 0x8800, word = top == 0x6000 || top == 0x6800;
            if (half || word) {
                int rt = h & 7, rn = (h >> 3) & 7, imm = (h >> 6) & 0x1F;
                bool store = top == 0x8000 || top == 0x6000;
                if ((self >> rn) & 1) out.push_back({store, half ? 2 : 4, imm * (half ? 2 : 4), store && ((arg1 >> rt) & 1)});
                if (!store) clobber(1u << rt);
                continue;
            }
            int top5 = h >> 11;
            if (top5 == 0x04 || top5 == 0x06 || top5 == 0x07 || top5 == 0x09 || top5 == 0x13 || top5 == 0x14 || top5 == 0x15)
                clobber(1u << ((h >> 8) & 7));
            else if (top5 <= 0x03 || top5 == 0x0F || (h & 0xFF00) == 0xB200 || ((h & 0xF000) == 0x5000 && (h & 0x0E00) >= 0x0600))
                clobber(1u << (h & 7));
            else if ((h & 0xFC00) == 0x4000 && ((h >> 6) & 0xF) != 8 && ((h >> 6) & 0xF) != 10 && ((h >> 6) & 0xF) != 11)
                clobber(1u << (h & 7));
            else if ((h & 0xFF00) == 0x4400)
                clobber(1u << ((h & 7) | ((h >> 4) & 8)));
            else if ((h & 0xFF00) == 0xBC00)
                clobber(h & 0xFF);
            continue;
        }
        uint16_t h2 = p[++i];
        if ((h & 0xF800) == 0xF000 && (h2 & 0xD000) == 0x9000) break;
        if (h == 0xE8BD && (h2 & 0x8000)) break;
        if ((h & 0xF800) == 0xF000 && (h2 & 0xC000) == 0xC000) {
            clobber(0xFu);
            continue;
        }
        int rn = h & 0xF, rt = h2 >> 12, imm = h2 & 0xFFF;
        int size = 0;
        bool store = false;
        switch (h & 0xFFF0) {
        case 0xF8A0: size = 2; store = true; break;
        case 0xF8B0:
        case 0xF9B0: size = 2; break;
        case 0xF8C0: size = 4; store = true; break;
        case 0xF8D0: size = 4; break;
        }
        if (size) {
            if ((self >> rn) & 1) out.push_back({store, size, imm, store && ((arg1 >> rt) & 1)});
            if (!store) clobber(1u << rt);
            continue;
        }
        if (h == 0xE8BD) clobber(h2 & 0x7FFF);
        else if (!(h2 & 0x8000) && ((h & 0xFA00) == 0xF000 || (h & 0xFA00) == 0xF200 || (h & 0xFE00) == 0xEA00)) {
            int rd = (h2 >> 8) & 0xF;
            if (rd != 15) clobber(1u << rd);
        }
    }
    return out;
}

std::vector<uintptr_t> PcRelativeTargets(uintptr_t fn, int maxHalfwords = 40) {
    std::vector<uintptr_t> out;
    if (!(fn & 1)) return out;
    auto* p = reinterpret_cast<const uint16_t*>(fn & ~static_cast<uintptr_t>(1));
    uint32_t literal[16] = {};
    uint32_t known = 0;
    for (int i = 0; i < maxHalfwords; ++i) {
        auto pc = reinterpret_cast<uintptr_t>(p + i) + 4;
        uint16_t h = p[i];
        bool wide = (h & 0xE000) == 0xE000 && (h & 0x1800) != 0;
        if (!wide) {
            if (h == 0x4770 || (h & 0xFF00) == 0xBD00 || (h & 0xF800) == 0xE000) break;
            if ((h & 0xF800) == 0x4800) {
                int rt = (h >> 8) & 7;
                uintptr_t at = (pc & ~static_cast<uintptr_t>(3)) + (h & 0xFF) * 4;
                if (InLibrary(at, 4)) {
                    std::memcpy(&literal[rt], reinterpret_cast<const void*>(at), 4);
                    known |= 1u << rt;
                }
            } else if ((h & 0xFF78) == 0x4478) {
                int rd = (h & 7) | ((h >> 4) & 8);
                if ((known >> rd) & 1) out.push_back(static_cast<uintptr_t>(literal[rd] + pc));
                known &= ~(1u << rd);
            }
            continue;
        }
        uint16_t h2 = p[++i];
        if ((h & 0xF800) == 0xF000 && (h2 & 0xD000) == 0x9000) break;
        if ((h & 0xFF7F) == 0xF85F) {
            int rt = h2 >> 12;
            uintptr_t base = pc & ~static_cast<uintptr_t>(3), imm = h2 & 0xFFF;
            uintptr_t at = (h & 0x80) ? base + imm : base - imm;
            if (InLibrary(at, 4)) {
                std::memcpy(&literal[rt], reinterpret_cast<const void*>(at), 4);
                known |= 1u << rt;
            }
        }
    }
    return out;
}

#elif defined(__aarch64__)

std::vector<ThisAccess> ThisAccesses(uintptr_t fn, int maxInsns = 48) {
    std::vector<ThisAccess> out;
    if (!fn || (fn & 3)) return out;
    auto* p = reinterpret_cast<const uint32_t*>(fn);
    uint32_t self = 1u << 0;
    uint32_t arg1 = 1u << 1;
    auto copy = [&](int rd, int rm) {
        self = (self & ~(1u << rd)) | (((self >> rm) & 1) << rd);
        arg1 = (arg1 & ~(1u << rd)) | (((arg1 >> rm) & 1) << rd);
    };
    auto clobber = [&](uint32_t regs) {
        self &= ~regs;
        arg1 &= ~regs;
    };
    for (int i = 0; i < maxInsns; ++i) {
        uint32_t in = p[i];
        int rd = in & 31, rn = (in >> 5) & 31;
        if ((in & 0xFFFFFC1F) == 0xD65F0000 || (in & 0xFC000000) == 0x14000000 || (in & 0xFFFFFC1F) == 0xD61F0000) break;
        if ((in & 0xFC000000) == 0x94000000 || (in & 0xFFFFFC1F) == 0xD63F0000) {
            clobber(0x7FFFFu);
            continue;
        }
        if ((in & 0x7FE0FFE0) == 0x2A0003E0) { copy(rd, (in >> 16) & 31); continue; }
        if ((in & 0xFFFFFC00) == 0x91000000) { copy(rd, rn); continue; }
        if ((in & 0x3B000000) == 0x39000000 || (in & 0x3B200C00) == 0x38000000) {
            bool vector = (in >> 26) & 1;
            int sizeLog = static_cast<int>(in >> 30), opc = (in >> 22) & 3;
            bool store = opc == 0;
            int offset = (in & 0x01000000) ? static_cast<int>((in >> 10) & 0xFFF) << sizeLog
                                           : static_cast<int32_t>(in << 11) >> 23;
            bool valid = !(sizeLog == 3 && opc >= 2) && !(sizeLog == 2 && opc == 3);
            if (!vector && valid && rn != 31 && ((self >> rn) & 1))
                out.push_back({store, 1 << sizeLog, offset, store && ((arg1 >> rd) & 1)});
            if (!vector && !store) clobber(1u << rd);
            continue;
        }
        if ((in & 0x3A000000) == 0x28000000) {
            if (!((in >> 26) & 1) && ((in >> 22) & 1)) clobber((1u << rd) | (1u << ((in >> 10) & 31)));
            continue;
        }
        if ((in & 0x1C000000) == 0x10000000 || (in & 0x0E000000) == 0x0A000000 || (in & 0x3B000000) == 0x18000000)
            clobber(1u << rd);
    }
    return out;
}

std::vector<uintptr_t> PcRelativeTargets(uintptr_t fn, int maxInsns = 32) {
    std::vector<uintptr_t> out;
    if (!fn || (fn & 3)) return out;
    auto* p = reinterpret_cast<const uint32_t*>(fn);
    uintptr_t value[32] = {};
    uint32_t known = 0;
    for (int i = 0; i < maxInsns; ++i) {
        auto pc = reinterpret_cast<uintptr_t>(p + i);
        uint32_t in = p[i];
        int rd = in & 31, rn = (in >> 5) & 31;
        if ((in & 0xFFFFFC1F) == 0xD65F0000 || (in & 0xFC000000) == 0x14000000) break;
        if ((in & 0x1F000000) == 0x10000000) {
            uint64_t raw = ((in >> 29) & 3) | (static_cast<uint64_t>((in >> 5) & 0x7FFFF) << 2);
            auto imm = static_cast<uintptr_t>(static_cast<int64_t>(raw << 43) >> 43);
            value[rd] = (in & 0x80000000) ? (pc & ~static_cast<uintptr_t>(0xFFF)) + (imm << 12) : pc + imm;
            known |= 1u << rd;
            continue;
        }
        if ((in & 0xBF800000) == 0x91000000) {
            if (rn != 31 && ((known >> rn) & 1)) {
                uintptr_t imm = static_cast<uintptr_t>((in >> 10) & 0xFFF) << ((in >> 22) & 1 ? 12 : 0);
                value[rd] = (in & 0x40000000) ? value[rn] - imm : value[rn] + imm;
                known |= 1u << rd;
                out.push_back(value[rd]);
            } else {
                known &= ~(1u << rd);
            }
            continue;
        }
        if ((in & 0xFFC00000) == 0xF9400000) {
            uintptr_t at = value[rn] + (static_cast<uintptr_t>((in >> 10) & 0xFFF) << 3);
            if (rn != 31 && ((known >> rn) & 1) && InLibrary(at, 8)) {
                std::memcpy(&value[rd], reinterpret_cast<const void*>(at), 8);
                known |= 1u << rd;
                out.push_back(value[rd]);
            } else {
                known &= ~(1u << rd);
            }
            continue;
        }
        if ((in & 0x1C000000) == 0x10000000 || (in & 0x0E000000) == 0x0A000000 || (in & 0x0A000000) == 0x08000000)
            known &= ~(1u << rd);
    }
    return out;
}

#else

std::vector<ThisAccess> ThisAccesses(uintptr_t, int = 0) { return {}; }
std::vector<uintptr_t> PcRelativeTargets(uintptr_t, int = 0) { return {}; }

#endif

void DetectModelInfoLayout() {
    constexpr uintptr_t P = sizeof(void*);
    int ref = -1, txd = -1, rw = -1, flags = -1, colStore = -1;
    auto addRef = ThisAccesses(Sym(Member("CBaseModelInfo", "AddRef", "Ev")));
    for (const auto& a : addRef)
        if (a.size == 2 && a.store) { ref = a.offset; break; }
    for (const auto& a : addRef)
        if (a.size == 2 && !a.store && a.offset != ref) { txd = a.offset; break; }
    for (const auto& a : ThisAccesses(Sym(Member("CClumpModelInfo", "SetClump", "EP7RpClump"))))
        if (a.size == static_cast<int>(P) && a.store && a.valueIsArg1) { rw = a.offset; break; }
    for (const auto& a : ThisAccesses(Sym(Member("CBaseModelInfo", "SetColModel", "EP9CColModelb")))) {
        if (a.size == 2 && a.store && flags < 0) flags = a.offset;
        if (a.size == static_cast<int>(P) && a.store && a.valueIsArg1 && colStore < 0) colStore = a.offset;
    }

    if (ref >= 0x08 && ref < 0x80 && !(ref & 1)) {
        uintptr_t t = static_cast<uintptr_t>(ref) + 2;
        if (txd >= 0 && static_cast<uintptr_t>(txd) != t) Log("model info: AddRef loads 0x%X, expected the txd index at 0x%X", txd, static_cast<unsigned>(t));
        uintptr_t col = (t + 0x0A + P - 1) & ~(P - 1);
        kMiRefCount = static_cast<uintptr_t>(ref);
        kMiTxdIndex = t;
        kMiFlags = t + 8;
        kMiColModel = col;
        kMiDrawDistance = col + P;
        kMiRwObject = col + 2 * P;
    }
    if (rw > 0 && rw < 0x100 && !(static_cast<uintptr_t>(rw) & (P - 1)) && static_cast<uintptr_t>(rw) != kMiRwObject) {
        Log("model info: SetClump stores at 0x%X, layout guess was 0x%X", rw, static_cast<unsigned>(kMiRwObject));
        kMiRwObject = static_cast<uintptr_t>(rw);
        kMiColModel = kMiRwObject - 2 * P;
        kMiDrawDistance = kMiRwObject - P;
    }
    if (flags > 0 && !(flags & 1) && static_cast<uintptr_t>(flags) < kMiColModel &&
        (colStore < 0 || static_cast<uintptr_t>(colStore) == kMiColModel)) {
        if (static_cast<uintptr_t>(flags) != kMiFlags)
            Log("model info: SetColModel writes the flags at 0x%X, layout guess was 0x%X", flags, static_cast<unsigned>(kMiFlags));
        kMiFlags = static_cast<uintptr_t>(flags);
    }
    Log("model info layout: refs 0x%X, txd 0x%X, flags 0x%X, col 0x%X, lod 0x%X, rw 0x%X, weapon info 0x%X "
        "(AddRef %d/%d, SetClump %d, SetColModel %d/%d)",
        static_cast<unsigned>(kMiRefCount), static_cast<unsigned>(kMiTxdIndex), static_cast<unsigned>(kMiFlags),
        static_cast<unsigned>(kMiColModel), static_cast<unsigned>(kMiDrawDistance), static_cast<unsigned>(kMiRwObject),
        static_cast<unsigned>(WeaponModelInfoSize()), ref, txd, rw, flags, colStore);
}

void DetectSeatOffsets() {
    constexpr int P = static_cast<int>(sizeof(void*));
    int cfgStruct = aml::CfgInt("gta", "veh_mi_struct", 0);
    if (cfgStruct > 0) {
        layout.vehMiStruct = static_cast<uintptr_t>(cfgStruct);
    } else {
        uintptr_t fn = Sym(Member("CVehicleModelInfo", "GetWheelPosn", "EiR7CVectorb"));
        if (!fn) fn = Sym(Member("CVehicleModelInfo", "GetWheelPosn", "EiP7CVectorb"));
        if (!fn) fn = Sym(Member("CVehicleModelInfo", "GetOriginalCompPosition", "ER7CVectori"));
        for (const auto& a : ThisAccesses(fn)) {
            if (!a.store && a.size == P && a.offset > static_cast<int>(kMiRwObject) && a.offset < 0x140) {
                layout.vehMiStruct = static_cast<uintptr_t>(a.offset);
                break;
            }
        }
    }

    int cfgPedVeh = aml::CfgInt("gta", "ped_vehicle", 0);
    if (cfgPedVeh > 0) {
        layout.pedVehicle = static_cast<uintptr_t>(cfgPedVeh);
    } else {
        uintptr_t fn = Sym(Member("CPed", "SetRadioStation", "Ev"));
        if (!fn) fn = reinterpret_cast<uintptr_t>(api.PedSetPositionInCar);
        for (const auto& a : ThisAccesses(fn, 64)) {
            if (!a.store && a.size == P && a.offset >= 0x400 && a.offset < 0xC00) {
                layout.pedVehicle = static_cast<uintptr_t>(a.offset);
                break;
            }
        }
    }

    int cfgDoor = aml::CfgInt("gta", "enter_car_target_door", 0);
    if (cfgDoor > 0) {
        layout.enterCarTargetDoor = static_cast<uintptr_t>(cfgDoor);
    } else if (api.EnterCarOppositeDoorFlag) {
        for (const auto& a : ThisAccesses(reinterpret_cast<uintptr_t>(api.EnterCarOppositeDoorFlag), 48)) {
            if (!a.store && a.size == 4 && a.offset >= 3 * P && a.offset < 0x80) {
                layout.enterCarTargetDoor = static_cast<uintptr_t>(a.offset);
                break;
            }
        }
    }
    layout.enterCarFlags = layout.enterCarTargetDoor - 4;
    layout.enterCarVehicle = layout.enterCarFlags - static_cast<uintptr_t>(P);

    Log("seat offsets: veh_mi_struct 0x%X, ped_vehicle 0x%X, enter_car(veh 0x%X, flags 0x%X, door 0x%X)",
        static_cast<unsigned>(layout.vehMiStruct), static_cast<unsigned>(layout.pedVehicle),
        static_cast<unsigned>(layout.enterCarVehicle), static_cast<unsigned>(layout.enterCarFlags),
        static_cast<unsigned>(layout.enterCarTargetDoor));
}

bool LooksLikeAudioSettings(uintptr_t base, size_t stride) {
    if (!base || (base & 3) || stride < 0x10 || stride > 0x80 || !InLibrary(base, stride * kVehicleCount)) return false;
    const auto* t = reinterpret_cast<const uint8_t*>(base);
    for (int i = 0; i < kVehicleCount; ++i) {
        const uint8_t* e = t + i * stride;
        int16_t player = 0, dummy = 0;
        std::memcpy(&player, e + 2, 2);
        std::memcpy(&dummy, e + 4, 2);
        if (e[0] > 10 || player < -1 || player > 1000 || dummy < -1 || dummy > 1000) return false;
    }
    return t[0] == 0 && t[25 * stride] == 4 && t[30 * stride] == 3 && t[81 * stride] == 2;
}

uint8_t* FindVehicleAudioSettings() {
    size_t stride = layout.audioSettingsSize;
    uintptr_t lib = aml::LibBase(kLib);
    if (uintptr_t a = Sym("gVehicleAudioSettings"); LooksLikeAudioSettings(a, stride)) return reinterpret_cast<uint8_t*>(a);
    uintptr_t fn = Sym(Member("CAEVehicleAudioEntity", "GetVehicleAudioSettings", "Es"));
    for (uintptr_t c : PcRelativeTargets(fn)) {
        for (uintptr_t base : {c, c + kFirstVehicle * stride}) {
            if (!LooksLikeAudioSettings(base, stride)) continue;
            Log("gVehicleAudioSettings at +0x%X", static_cast<unsigned>(base - lib));
            return reinterpret_cast<uint8_t*>(base);
        }
    }
    Log("gVehicleAudioSettings not found (GetVehicleAudioSettings %s)", fn ? "not understood" : "missing");
    return nullptr;
}

}

uintptr_t Sym(const std::string& name) {
    return aml::Sym(kLib, name.c_str());
}

std::string Member(const char* cls, const char* name, const char* sig) {
    std::string c(cls), n(name);
    return "_ZN" + std::to_string(c.size()) + c + std::to_string(n.size()) + n + sig;
}

bool Init() {
    if (!aml::LibBase(kLib)) return false;
    g_missing = 0;

    Bind(api.GameProcess, Member("CGame", "Process", "Ev"));
    Bind(api.modelInfoPtrs, Member("CModelInfo", "ms_modelInfoPtrs", "E"));

    Bind(api.RequestModel, Member("CStreaming", "RequestModel", "Eii"));
    Bind(api.LoadAllRequestedModels, Member("CStreaming", "LoadAllRequestedModels", "Eb"));
    Bind(api.RemoveModel, Member("CStreaming", "RemoveModel", "Ei"));

    Bind(api.FindTxdSlot, Member("CTxdStore", "FindTxdSlot", "EPKc"));
    Bind(api.AddTxdSlot, Member("CTxdStore", "AddTxdSlot", "EPKc"), false);
    Bind(api.AddTxdSlotDb, Member("CTxdStore", "AddTxdSlot", "EPKcS1_b"), false);
    if (!api.AddTxdSlot && !api.AddTxdSlotDb) Log("libGTASA: missing CTxdStore::AddTxdSlot");
    Bind(api.LoadTxd, Member("CTxdStore", "LoadTxd", "EiPKc"));
    Bind(api.TxdAddRef, Member("CTxdStore", "AddRef", "Ei"));
    Bind(api.TxdRemoveRef, Member("CTxdStore", "RemoveRef", "Ei"));
    Bind(api.PushCurrentTxd, Member("CTxdStore", "PushCurrentTxd", "Ev"));
    Bind(api.PopCurrentTxd, Member("CTxdStore", "PopCurrentTxd", "Ev"));
    BindAny(api.SetCurrentTxd, {Member("CTxdStore", "SetCurrentTxd", "EiPKc"), Member("CTxdStore", "SetCurrentTxd", "Ei")});
    Bind(api.UseCommonVehicleTxd, Member("CVehicleModelInfo", "UseCommonVehicleTexDicationary", "Ev"));
    Bind(api.StopCommonVehicleTxd, Member("CVehicleModelInfo", "StopUsingCommonVehicleTexDicationary", "Ev"));

    Bind(api.ClumpSetClump, Member("CClumpModelInfo", "SetClump", "EP7RpClump"));
    Bind(api.VehicleSetClump, Member("CVehicleModelInfo", "SetClump", "EP7RpClump"));
    Bind(api.PedSetClump, Member("CPedModelInfo", "SetClump", "EP7RpClump"));
    Bind(api.WeaponSetClump, Member("CWeaponModelInfo", "SetClump", "EP7RpClump"));
    Bind(api.AtomicSetAtomic, Member("CAtomicModelInfo", "SetAtomic", "EP8RpAtomic"));
    Bind(api.ClumpDeleteRwObject, Member("CClumpModelInfo", "DeleteRwObject", "Ev"));
    Bind(api.VehicleDeleteRwObject, Member("CVehicleModelInfo", "DeleteRwObject", "Ev"), false);
    Bind(api.PedDeleteRwObject, Member("CPedModelInfo", "DeleteRwObject", "Ev"), false);
    Bind(api.AtomicDeleteRwObject, Member("CAtomicModelInfo", "DeleteRwObject", "Ev"));

    BindAny(api.ColModelCtor, {"_ZN9CColModelC1Ev", "_ZN9CColModelC2Ev"});
    BindAny(api.LoadCol1, {Member("CFileLoader", "LoadCollisionModel", "EPhR9CColModelPKc"), Member("CFileLoader", "LoadCollisionModel", "EPhR9CColModel")});
    Bind(api.LoadCol2, Member("CFileLoader", "LoadCollisionModelVer2", "EPhjR9CColModelPKc"));
    Bind(api.LoadCol3, Member("CFileLoader", "LoadCollisionModelVer3", "EPhjR9CColModelPKc"));
    Bind(api.LoadCol4, Member("CFileLoader", "LoadCollisionModelVer4", "EPvjR9CColModelPKc"), false);
    if (!api.LoadCol4) Bind(api.LoadCol4, Member("CFileLoader", "LoadCollisionModelVer4", "EPhjR9CColModelPKc"));
    Bind(api.CollisionSetModelInfo, Member("CCollisionPlugin", "SetModelInfo", "EP15CClumpModelInfo"));
    Bind(api.SetColModel, Member("CBaseModelInfo", "SetColModel", "EP9CColModelb"));
    Bind(api.DeleteCollisionModel, Member("CBaseModelInfo", "DeleteCollisionModel", "Ev"));

    BindAny(api.RwStreamOpen, {"RwStreamOpen", "_Z12RwStreamOpen12RwStreamType18RwStreamAccessTypePKv"});
    BindAny(api.RwStreamClose, {"RwStreamClose", "_Z13RwStreamCloseP8RwStreamPv"});
    BindAny(api.RwStreamFindChunk, {"RwStreamFindChunk", "_Z17RwStreamFindChunkP8RwStreamjPjS1_"});
    BindAny(api.RpClumpStreamRead, {"RpClumpStreamRead", "_Z17RpClumpStreamReadP8RwStream"});
    BindAny(api.RpClumpDestroy, {"RpClumpDestroy", "_Z14RpClumpDestroyP7RpClump"});
    Bind(api.TexDictGtaStreamRead, "_Z28RwTexDictionaryGtaStreamReadP8RwStream", false);
    BindAny(api.TexDictStreamRead, {"RwTexDictionaryStreamRead", "_Z25RwTexDictionaryStreamReadP8RwStream"});
    BindAny(api.TexDictGetCurrent, {"RwTexDictionaryGetCurrent", "_Z25RwTexDictionaryGetCurrentv"});
    BindAny(api.TexDictSetCurrent, {"RwTexDictionarySetCurrent", "_Z25RwTexDictionarySetCurrentP15RwTexDictionary"});
    BindAny(api.TexDictDestroy, {"RwTexDictionaryDestroy", "_Z22RwTexDictionaryDestroyP15RwTexDictionary"});
    BindAny(api.TexDictFindNamedTexture, {"RwTexDictionaryFindNamedTexture", "_Z31RwTexDictionaryFindNamedTextureP15RwTexDictionaryPKc"});
    BindAny(api.TextureGetFindCallBack, {"RwTextureGetFindCallBack", "_Z24RwTextureGetFindCallBackv"});
    BindAny(api.TextureSetFindCallBack, {"RwTextureSetFindCallBack", "_Z24RwTextureSetFindCallBackPFP9RwTexturePKcE"});
    BindAny(api.RpClumpForAllAtomics, {"RpClumpForAllAtomics", "_Z20RpClumpForAllAtomicsP7RpClumpPFP8RpAtomicS2_PvES3_"});
    BindAny(api.RpAtomicClone, {"RpAtomicClone", "_Z13RpAtomicCloneP8RpAtomic"});
    BindAny(api.RpAtomicSetFrame, {"RpAtomicSetFrame", "_Z16RpAtomicSetFrameP8RpAtomicP7RwFrame"});
    BindAny(api.RwFrameCreate, {"RwFrameCreate", "_Z13RwFrameCreatev"});

    Bind(api.fxManager, "g_fxMan");
    BindAny(api.CreateFxSystem, {
        Member("FxManager_c", "CreateFxSystem", "EPcP5RwV3dP11RwMatrixTagh"),
        Member("FxManager_c", "CreateFxSystem", "EPKcP5RwV3dP11RwMatrixTagh"),
        Member("FxManager_c", "CreateFxSystem", "EPcP5RwV3dP11RwMatrixTagb"),
    });
    Bind(api.FxPlay, Member("FxSystem_c", "Play", "Ev"));
    Bind(api.FxPlayAndKill, Member("FxSystem_c", "PlayAndKill", "Ev"));
    Bind(api.FxKill, Member("FxSystem_c", "Kill", "Ev"));

    Bind(api.camera, "TheCamera");
    Bind(api.CamShakeNoPos, "_Z13CamShakeNoPosP7CCameraf");

    Bind(api.vehiclePool, Member("CPools", "ms_pVehiclePool", "E"));
    Bind(api.pedPool, Member("CPools", "ms_pPedPool", "E"));
    Bind(api.GetVehicle, Member("CPools", "GetVehicle", "Ei"));
    Bind(api.GetPed, Member("CPools", "GetPed", "Ei"));
    Bind(api.FindPlayerPed, "_Z13FindPlayerPedi");
    BindAny(api.FindPlayerVehicle, {"_Z17FindPlayerVehicleib", "_Z17FindPlayerVehicleii"});
    api.automobileVtable = Sym("_ZTV11CAutomobile");
    if (api.automobileVtable) api.automobileVtable += 2 * sizeof(void*);
    Bind(api.AutomobileSetModelIndex, Member("CAutomobile", "SetModelIndex", "Ej"));
    Bind(api.VehicleSetupRender, Member("CVehicle", "SetupRender", "Ev"));
    Bind(api.VehicleResetAfterRender, Member("CVehicle", "ResetAfterRender", "Ev"));
    Bind(api.PedAddWeaponModel, Member("CPed", "AddWeaponModel", "Ei"));
    Bind(api.PedRemoveWeaponModel, Member("CPed", "RemoveWeaponModel", "Ei"));
    Bind(api.EntityDeleteRwObject, Member("CEntity", "DeleteRwObject", "Ev"));
    BindAny(api.WeaponFire, {
        Member("CAEWeaponAudioEntity", "WeaponFire", "E11eWeaponTypeP9CPhysicali"),
        Member("CAEWeaponAudioEntity", "WeaponFire", "EiP9CPhysicali"),
    });

    Bind(api.PedSetPositionInCar, Member("CPed", "SetPedPositionInCar", "Ev"), false);
    api.GetPositionToOpenCarDoor = reinterpret_cast<Vec3 (*)(const void*, int)>(
        Sym(Member("CCarEnterExit", "GetPositionToOpenCarDoor", "EPK8CVehiclei")));
    if (!api.GetPositionToOpenCarDoor) {
        api.GetPositionToOpenCarDoor = reinterpret_cast<Vec3 (*)(const void*, int)>(
            Sym(Member("CCarEnterExit", "GetPositionToOpenCarDoor", "EP8CVehiclei")));
    }
    if (!api.GetPositionToOpenCarDoor) {
        api.GetPositionToOpenCarDoorOut = reinterpret_cast<Vec3* (*)(Vec3*, const void*, int)>(
            Sym(Member("CCarEnterExit", "GetPositionToOpenCarDoor", "EP7CVectorPK8CVehiclei")));
        if (!api.GetPositionToOpenCarDoorOut) {
            api.GetPositionToOpenCarDoorOut = reinterpret_cast<Vec3* (*)(Vec3*, const void*, int)>(
                Sym(Member("CCarEnterExit", "GetPositionToOpenCarDoor", "EP7CVectorP8CVehiclei")));
        }
    }
    api.ComputeDoorFlag = reinterpret_cast<int (*)(const void*, int, bool)>(
        Sym(Member("CCarEnterExit", "ComputeDoorFlag", "EPK8CVehicleib")));
    if (!api.ComputeDoorFlag) {
        api.ComputeDoorFlag = reinterpret_cast<int (*)(const void*, int, bool)>(
            Sym(Member("CCarEnterExit", "ComputeDoorFlag", "EP8CVehicleib")));
    }
    api.IsRoomForPedToLeaveCar = reinterpret_cast<bool (*)(const void*, int, Vec3*)>(
        Sym(Member("CCarEnterExit", "IsRoomForPedToLeaveCar", "EPK8CVehicleiP7CVector")));
    if (!api.IsRoomForPedToLeaveCar) {
        api.IsRoomForPedToLeaveCar = reinterpret_cast<bool (*)(const void*, int, Vec3*)>(
            Sym(Member("CCarEnterExit", "IsRoomForPedToLeaveCar", "EP8CVehicleiP7CVector")));
    }
    api.ComputeTargetDoorToExit = reinterpret_cast<int (*)(const void*, const void*)>(
        Sym(Member("CCarEnterExit", "ComputeTargetDoorToExit", "EPK8CVehiclePK4CPed")));
    if (!api.ComputeTargetDoorToExit) {
        api.ComputeTargetDoorToExit = reinterpret_cast<int (*)(const void*, const void*)>(
            Sym(Member("CCarEnterExit", "ComputeTargetDoorToExit", "EP8CVehicleP4CPed")));
    }
    api.ComputeTargetDoorToEnterAsPassenger = reinterpret_cast<int (*)(const void*, int)>(
        Sym(Member("CCarEnterExit", "ComputeTargetDoorToEnterAsPassenger", "EPK8CVehiclei")));
    if (!api.ComputeTargetDoorToEnterAsPassenger) {
        api.ComputeTargetDoorToEnterAsPassenger = reinterpret_cast<int (*)(const void*, int)>(
            Sym(Member("CCarEnterExit", "ComputeTargetDoorToEnterAsPassenger", "EP8CVehiclei")));
    }
    api.ComputePassengerIndexFromCarDoor = reinterpret_cast<int (*)(const void*, int)>(
        Sym(Member("CCarEnterExit", "ComputePassengerIndexFromCarDoor", "EPK8CVehiclei")));
    if (!api.ComputePassengerIndexFromCarDoor) {
        api.ComputePassengerIndexFromCarDoor = reinterpret_cast<int (*)(const void*, int)>(
            Sym(Member("CCarEnterExit", "ComputePassengerIndexFromCarDoor", "EP8CVehiclei")));
    }
    api.ComputeSlowJackedPed = reinterpret_cast<void* (*)(const void*, int)>(
        Sym(Member("CCarEnterExit", "ComputeSlowJackedPed", "EPK8CVehiclei")));
    if (!api.ComputeSlowJackedPed) {
        api.ComputeSlowJackedPed = reinterpret_cast<void* (*)(const void*, int)>(
            Sym(Member("CCarEnterExit", "ComputeSlowJackedPed", "EP8CVehiclei")));
    }
    api.GetNearestCarPassengerDoor = reinterpret_cast<bool (*)(const void*, const void*, Vec3*, int*, bool, bool, bool)>(
        Sym(Member("CCarEnterExit", "GetNearestCarPassengerDoor", "EPK4CPedPK8CVehicleP7CVectorPibbb")));
    if (!api.GetNearestCarPassengerDoor) {
        api.GetNearestCarPassengerDoor = reinterpret_cast<bool (*)(const void*, const void*, Vec3*, int*, bool, bool, bool)>(
            Sym(Member("CCarEnterExit", "GetNearestCarPassengerDoor", "EP4CPedP8CVehicleP7CVectorPibbb")));
    }
    for (const char* sig : {"EPK4CPedPK8CVehicleR7CVectorRi", "EPK4CPedPK8CVehicleP7CVectorPi",
                            "EP4CPedP8CVehicleR7CVectorRi", "EP4CPedP8CVehicleP7CVectorPi"}) {
        api.GetNearestCarDoor = reinterpret_cast<bool (*)(const void*, const void*, Vec3*, int*)>(
            Sym(Member("CCarEnterExit", "GetNearestCarDoor", sig)));
        if (api.GetNearestCarDoor) break;
    }
    api.EnterCarOppositeDoorFlag = reinterpret_cast<int (*)(const void*)>(
        Sym("_ZNK20CTaskComplexEnterCar31ComputeTargetDoorOppositeToFlagEv"));
    if (!api.EnterCarOppositeDoorFlag) {
        api.EnterCarOppositeDoorFlag = reinterpret_cast<int (*)(const void*)>(
            Sym(Member("CTaskComplexEnterCar", "ComputeTargetDoorOppositeToFlag", "Ev")));
    }
    api.EnterCarCreateSubTask = reinterpret_cast<void* (*)(void*, int, void*)>(
        Sym(Member("CTaskComplexEnterCar", "CreateSubTask", "EiP4CPed")));

    layout.entMatrix = aml::CfgInt("gta", "entity_matrix", kDefEntMatrix);
    layout.entPlacement = aml::CfgInt("gta", "entity_placement", kDefEntPlacement);
    layout.entRwObject = aml::CfgInt("gta", "entity_rwobject", kDefEntRwObject);
    int entModel = aml::CfgInt("gta", "entity_model_offset", 0);
    g_entModelForced = entModel > 0;
    layout.entModel = g_entModelForced ? static_cast<uintptr_t>(entModel) : kDefEntModel;
    layout.matPos = aml::CfgInt("gta", "matrix_pos", 0x30);
    layout.vehicleInfoSize = aml::CfgInt("gta", "vehicle_info_size", 0);
    layout.weaponInfoSize = aml::CfgInt("gta", "weapon_info_size", 0);
    layout.audioSettingsSize = aml::CfgInt("gta", "audio_settings_size", 0x24);

    Log("libGTASA symbols resolved, %d missing", g_missing);
    DetectModelInfoLayout();
    DetectSeatOffsets();
    Log("entity layout: matrix 0x%X, placement 0x%X, rw object 0x%X, model 0x%X%s",
        static_cast<unsigned>(layout.entMatrix), static_cast<unsigned>(layout.entPlacement),
        static_cast<unsigned>(layout.entRwObject), static_cast<unsigned>(layout.entModel),
        g_entModelForced ? " (entity_model_offset)" : "");
    api.vehicleAudioSettings = FindVehicleAudioSettings();
    return api.GameProcess != nullptr;
}

int AddTxdSlot(const char* name) {
    if (api.AddTxdSlotDb) return api.AddTxdSlotDb(name, "txd", false);
    return api.AddTxdSlot ? api.AddTxdSlot(name) : -1;
}

bool EntityPos(void* entity, Vec3& out) {
    if (!entity) return false;
    auto* matrix = Field<uint8_t*>(entity, layout.entMatrix);
    const float* p = matrix ? reinterpret_cast<const float*>(matrix + layout.matPos)
                            : reinterpret_cast<const float*>(static_cast<uint8_t*>(entity) + layout.entPlacement);
    out = {p[0], p[1], p[2]};
    return true;
}

bool CameraRight(Vec3& out) {
    if (!api.camera) return false;
    auto* matrix = Field<uint8_t*>(api.camera, layout.entMatrix);
    if (!matrix) return false;
    const float* r = reinterpret_cast<const float*>(matrix + layout.matRight);
    out = {r[0], r[1], r[2]};
    return true;
}

int EntityModel(void* entity) {
    return entity ? Field<uint16_t>(entity, layout.entModel) : -1;
}

void* EntityRwObject(void* entity) {
    return entity ? Field<void*>(entity, layout.entRwObject) : nullptr;
}

void CheckEntityLayout() {
    static bool done = false;
    static int rounds = 0;
    static uint32_t last = 0;
    if (done || g_entModelForced || !api.vehiclePool || !*api.vehiclePool || !api.GetVehicle) return;
    uint32_t now = Ticks();
    if (last && now - last < 1000) return;
    last = now;

    struct Pool { uint8_t* objects; uint8_t* byteMap; int size; };
    const auto* pool = static_cast<const Pool*>(*api.vehiclePool);
    if (!pool->byteMap || pool->size <= 0 || pool->size > 0x10000) return;
    auto isVehicle = [](void* e, uintptr_t offset) {
        int m = Field<uint16_t>(e, offset);
        return m >= kFirstVehicle && m < kFirstVehicle + kVehicleCount;
    };
    int total = 0, fitDefault = 0, fitAlt = 0;
    for (int i = 0; i < pool->size && total < 64; ++i) {
        uint8_t flag = pool->byteMap[i];
        if (flag & 0x80) continue;
        void* e = api.GetVehicle((i << 8) | flag);
        if (!e) continue;
        ++total;
        fitDefault += isVehicle(e, kDefEntModel);
        fitAlt += isVehicle(e, kAltEntModel);
    }
    if (!total) return;
    ++rounds;
    if (fitDefault == total) {
        done = true;
        layout.entModel = kDefEntModel;
        Log("entity model offset 0x%X confirmed on %d vehicles", static_cast<unsigned>(kDefEntModel), total);
    } else if (total >= 3 && fitDefault == 0 && fitAlt == total) {
        done = true;
        layout.entModel = kAltEntModel;
        Log("entity model offset: 0x%X fits none of %d vehicles, 0x%X fits all, using 0x%X",
            static_cast<unsigned>(kDefEntModel), total, static_cast<unsigned>(kAltEntModel), static_cast<unsigned>(kAltEntModel));
    } else if (rounds >= 30) {
        done = true;
        Log("entity model offset unclear (0x%X fits %d, 0x%X fits %d of %d vehicles), keeping 0x%X; "
            "set entity_model_offset in [gta] if vehicles are not recognised",
            static_cast<unsigned>(kDefEntModel), fitDefault, static_cast<unsigned>(kAltEntModel), fitAlt, total,
            static_cast<unsigned>(layout.entModel));
    }
}

size_t VehicleInfoSize() {
    if (layout.vehicleInfoSize) return layout.vehicleInfoSize;
    size_t stride = 0;
    for (int m = 400; m < 410; ++m) {
        auto a = reinterpret_cast<uintptr_t>(ModelInfo(m));
        auto b = reinterpret_cast<uintptr_t>(ModelInfo(m + 1));
        if (!a || !b || b <= a) continue;
        size_t d = b - a;
        if (!stride || d < stride) stride = d;
    }
    if (stride < 0x200 || stride > 0x1000) {
        Log("vehicle model info size unknown (%u), set vehicle_info_size in [gta]", static_cast<unsigned>(stride));
        return 0;
    }
    layout.vehicleInfoSize = stride;
    Log("vehicle model info size 0x%X", static_cast<unsigned>(stride));
    return stride;
}

namespace {

struct MemoryStream {
    std::vector<unsigned char> data;
    struct { unsigned char* start; uint32_t length; } memory{};
    RwStream* stream = nullptr;

    explicit MemoryStream(const std::string& path) {
        if (!api.RwStreamOpen) return;
        FILE* f = std::fopen(path.c_str(), "rb");
        if (!f) {
            Log("cannot open %s", path.c_str());
            return;
        }
        std::fseek(f, 0, SEEK_END);
        long size = std::ftell(f);
        std::fseek(f, 0, SEEK_SET);
        if (size > 0) {
            data.resize(static_cast<size_t>(size));
            if (std::fread(data.data(), 1, data.size(), f) != data.size()) data.clear();
        }
        std::fclose(f);
        if (data.empty()) {
            Log("cannot read %s", path.c_str());
            return;
        }
        memory.start = data.data();
        memory.length = static_cast<uint32_t>(data.size());
        stream = api.RwStreamOpen(3 , 1 , &memory);
        if (!stream) Log("RwStreamOpen(memory) failed for %s", path.c_str());
    }
    ~MemoryStream() {
        if (stream) api.RwStreamClose(stream, &memory);
    }
};

RwTexDictionary* g_findDict = nullptr;
TextureFindCallback g_findNext = nullptr;

RwTexture* FindTextureOwnFirst(const char* name) {
    if (g_findDict && name)
        if (RwTexture* t = api.TexDictFindNamedTexture(g_findDict, name)) return t;
    return g_findNext ? g_findNext(name) : nullptr;
}

constexpr uint32_t kRwStruct = 0x01;
constexpr uint32_t kRwExtension = 0x03;
constexpr uint32_t kRwClump = 0x10;
constexpr uint32_t kRwTextureNative = 0x15;
constexpr uint32_t kRwTexDictionary = 0x16;
constexpr uint32_t kRwCollisionPlugin = 0x253F2FA;
constexpr uint32_t kColScratchSize = 0x10000;

uint32_t U32(const std::vector<unsigned char>& d, size_t at) {
    uint32_t v = 0;
    if (at + 4 <= d.size()) std::memcpy(&v, d.data() + at, 4);
    return v;
}

uint16_t U16(const std::vector<unsigned char>& d, size_t at) {
    uint16_t v = 0;
    if (at + 2 <= d.size()) std::memcpy(&v, d.data() + at, 2);
    return v;
}

bool FindChunk(const std::vector<unsigned char>& d, size_t from, size_t to, uint32_t type, size_t& body, size_t& end,
               uint32_t* declared = nullptr) {
    to = std::min(to, d.size());
    for (size_t at = from; at < to && to - at >= 12;) {
        uint32_t t = U32(d, at), len = U32(d, at + 4);
        size_t start = at + 12;
        size_t stop = len > to - start ? to : start + len;
        if (t == type) {
            body = start;
            end = stop;
            if (declared) *declared = len;
            return true;
        }
        at = stop;
    }
    return false;
}

uint32_t EmbeddedCollisionSize(const std::vector<unsigned char>& d) {
    size_t clump, clumpEnd, ext, extEnd, col, colEnd;
    uint32_t size = 0;
    if (!FindChunk(d, 0, d.size(), kRwClump, clump, clumpEnd)) return 0;
    if (!FindChunk(d, clump, clumpEnd, kRwExtension, ext, extEnd)) return 0;
    if (!FindChunk(d, ext, extEnd, kRwCollisionPlugin, col, colEnd, &size)) return 0;
    return size;
}

std::string TexDictSummary(const std::vector<unsigned char>& d) {
    size_t dict, dictEnd, st, stEnd;
    if (!FindChunk(d, 0, d.size(), kRwTexDictionary, dict, dictEnd) || !FindChunk(d, dict, dictEnd, kRwStruct, st, stEnd))
        return "no texture dictionary chunk";
    unsigned count = U16(d, st), read = 0, w = 0, h = 0;
    uint32_t platform = 0, format = 0;
    for (size_t at = stEnd; at < dictEnd && dictEnd - at >= 12;) {
        uint32_t t = U32(d, at), len = U32(d, at + 4);
        size_t start = at + 12, stop = len > dictEnd - start ? dictEnd : start + len;
        size_t body, bodyEnd;
        if (t == kRwTextureNative && FindChunk(d, start, stop, kRwStruct, body, bodyEnd) && bodyEnd - body >= 88) {
            ++read;
            unsigned tw = U16(d, body + 80), th = U16(d, body + 82);
            if (tw * th > w * h) {
                w = tw;
                h = th;
                platform = U32(d, body);
                format = U32(d, body + 76);
            }
        }
        at = stop;
    }
    char fmt[16];
    if (platform == 9 && format > 0xFF) std::snprintf(fmt, sizeof(fmt), "%.4s", reinterpret_cast<const char*>(&format));
    else std::snprintf(fmt, sizeof(fmt), "format %u", static_cast<unsigned>(format));
    char out[160];
    std::snprintf(out, sizeof(out), "%u of %u textures found, largest %ux%u (platform %u, %s)", read, count, w, h,
                  static_cast<unsigned>(platform), fmt);
    return out;
}

void DropIfIncomplete(const std::string& path, const std::vector<unsigned char>& data) {
    if (AssetDataComplete(path, data.data(), data.size())) return;
    if (path.rfind(CacheDir(), 0) != 0) {
        Log("%s: the file is incomplete (%u bytes)", path.c_str(), static_cast<unsigned>(data.size()));
        return;
    }
    std::remove(path.c_str());
    Log("%s: the file is incomplete (%u bytes, its download was cut short), removed from the cache so it is "
        "downloaded again on the next connect", path.c_str(), static_cast<unsigned>(data.size()));
}

constexpr size_t kColTargetSize = 0x100;

void* CollisionTargetTemplate() {
    for (int m = kFirstVehicle; m < kFirstVehicle + kVehicleCount; ++m)
        if (void* mi = ModelInfo(m)) return mi;
    return nullptr;
}

}

RwTexDictionary* ReadTexDictionary(const std::string& path) {
    if (!api.RwStreamFindChunk) return nullptr;
    auto read = api.TexDictGtaStreamRead ? api.TexDictGtaStreamRead : api.TexDictStreamRead;
    if (!read) return nullptr;
    MemoryStream s(path);
    if (!s.stream) return nullptr;
    if (!api.RwStreamFindChunk(s.stream, kRwTexDictionary, nullptr, nullptr)) {
        Log("%s: no texture dictionary chunk", path.c_str());
        DropIfIncomplete(path, s.data);
        return nullptr;
    }
    RwTexDictionary* dict = read(s.stream);
    if (!dict) {
        Log("%s: texture dictionary could not be read (%s)", path.c_str(), TexDictSummary(s.data).c_str());
        DropIfIncomplete(path, s.data);
    }
    return dict;
}

RpClump* ReadClumpWithTextures(const std::string& dffPath, RwTexDictionary* dict, bool vehicle, void** col) {
    if (col) *col = nullptr;
    if (!api.RwStreamFindChunk || !api.RpClumpStreamRead) return nullptr;
    MemoryStream s(dffPath);
    if (!s.stream) return nullptr;
    uint32_t colSize = EmbeddedCollisionSize(s.data);
    if (colSize > kColScratchSize) {
        Log("%s: its collision is %u bytes, the game reads at most %u, not loading it", dffPath.c_str(),
            static_cast<unsigned>(colSize), static_cast<unsigned>(kColScratchSize));
        return nullptr;
    }
    if (!api.RwStreamFindChunk(s.stream, kRwClump, nullptr, nullptr)) {
        Log("%s: no clump chunk", dffPath.c_str());
        DropIfIncomplete(dffPath, s.data);
        return nullptr;
    }

    std::vector<unsigned char> target;
    void* model = api.CollisionSetModelInfo ? CollisionTargetTemplate() : nullptr;
    if (model) {
        auto* bytes = static_cast<unsigned char*>(model);
        target.assign(bytes, bytes + std::max(kColTargetSize, kMiRwObject + sizeof(void*)));
        Field<void*>(target.data(), kMiColModel) = nullptr;
        Field<uint16_t>(target.data(), kMiFlags) &= static_cast<uint16_t>(~(kMiOwnsColModel | kMiColStreamedWithModel));
        api.CollisionSetModelInfo(target.data());
    } else if (colSize) {
        Log("%s: carries a collision, but the game's collision target cannot be set, not loading it", dffPath.c_str());
        return nullptr;
    }

    RwTexDictionary* previous = api.TexDictGetCurrent ? api.TexDictGetCurrent() : nullptr;
    if (dict && api.TexDictSetCurrent) api.TexDictSetCurrent(dict);
    if (vehicle && api.UseCommonVehicleTxd) api.UseCommonVehicleTxd();

    bool ownFind = dict && api.TexDictFindNamedTexture && api.TextureGetFindCallBack && api.TextureSetFindCallBack;
    TextureFindCallback installed = nullptr;
    if (ownFind) {
        installed = api.TextureGetFindCallBack();
        g_findDict = dict;
        g_findNext = installed != &FindTextureOwnFirst ? installed : nullptr;
        api.TextureSetFindCallBack(&FindTextureOwnFirst);
    }
    RpClump* clump = api.RpClumpStreamRead(s.stream);
    if (ownFind) {
        api.TextureSetFindCallBack(installed);
        g_findDict = nullptr;
        g_findNext = nullptr;
    }

    if (vehicle && api.StopCommonVehicleTxd) api.StopCommonVehicleTxd();
    if (api.TexDictSetCurrent) api.TexDictSetCurrent(previous);

    if (model) {
        api.CollisionSetModelInfo(nullptr);
        if (Field<void*>(target.data(), kMiColModel)) {
            if (col && clump) *col = Field<void*>(target.data(), kMiColModel);
            else if (api.DeleteCollisionModel) api.DeleteCollisionModel(target.data());
        }
    }
    if (!clump) DropIfIncomplete(dffPath, s.data);
    return clump;
}

}
