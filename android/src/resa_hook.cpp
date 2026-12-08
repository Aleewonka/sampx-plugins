#include "resa_hook.h"
#include "util.h"

#include <sys/mman.h>
#include <unistd.h>

#include <cstring>
#include <vector>

#if !defined(__aarch64__)
#error "the ReSAMP build is arm64 only"
#endif

namespace sx::resa {

namespace {

constexpr uint32_t kLdrX17Lit8 = 0x58000051;
constexpr uint32_t kBrX17 = 0xD61F0220;
constexpr size_t kPatchSize = 16;
constexpr size_t kStolen = kPatchSize / 4;

int64_t SignExtend(uint64_t v, int bits) {
    uint64_t m = 1ull << (bits - 1);
    return static_cast<int64_t>((v ^ m) - m);
}

struct Emitter {
    std::vector<uint32_t> code;
    void Op(uint32_t v) { code.push_back(v); }
    void Quad(uint64_t v) {
        code.push_back(static_cast<uint32_t>(v));
        code.push_back(static_cast<uint32_t>(v >> 32));
    }
    void LoadImm(uint32_t reg, uint64_t value) {
        Op(0x58000040 | reg);
        Op(0x14000003);
        Quad(value);
    }
    void Jump(uint64_t target) {
        Op(kLdrX17Lit8);
        Op(kBrX17);
        Quad(target);
    }
};

bool Relocate(Emitter& e, uint32_t ins, uint64_t pc) {
    if ((ins & 0x7C000000) == 0x14000000) {
        uint64_t target = pc + SignExtend(ins & 0x03FFFFFF, 26) * 4;
        if (ins & 0x80000000) {
            e.Op(0x58000071);
            e.Op(0xD63F0220);
            e.Op(0x14000003);
            e.Quad(target);
        } else {
            e.Jump(target);
        }
        return true;
    }
    bool bcond = (ins & 0xFF000010) == 0x54000000;
    bool cbz = (ins & 0x7E000000) == 0x34000000;
    bool tbz = (ins & 0x7E000000) == 0x36000000;
    if (bcond || cbz || tbz) {
        uint64_t target;
        uint32_t rewritten;
        if (tbz) {
            target = pc + SignExtend((ins >> 5) & 0x3FFF, 14) * 4;
            rewritten = (ins & ~(0x3FFFu << 5)) | (2u << 5);
        } else {
            target = pc + SignExtend((ins >> 5) & 0x7FFFF, 19) * 4;
            rewritten = (ins & ~(0x7FFFFu << 5)) | (2u << 5);
        }
        e.Op(rewritten);
        e.Op(0x14000005);
        e.Jump(target);
        return true;
    }
    if ((ins & 0x1F000000) == 0x10000000) {
        uint32_t rd = ins & 0x1F;
        uint64_t imm = (((ins >> 5) & 0x7FFFF) << 2) | ((ins >> 29) & 3);
        uint64_t value;
        if (ins & 0x80000000) value = (pc & ~0xFFFull) + (SignExtend(imm, 21) << 12);
        else value = pc + SignExtend(imm, 21);
        e.LoadImm(rd, value);
        return true;
    }
    uint32_t top = ins & 0xFF000000;
    if (top == 0x18000000 || top == 0x58000000 || top == 0x98000000 || top == 0xD8000000) {
        if (top == 0xD8000000) {
            e.Op(0xD503201F);
            return true;
        }
        uint32_t rt = ins & 0x1F;
        uint64_t addr = pc + SignExtend((ins >> 5) & 0x7FFFF, 19) * 4;
        e.LoadImm(17, addr);
        if (top == 0x18000000) e.Op(0xB9400000 | (17u << 5) | rt);
        else if (top == 0x58000000) e.Op(0xF9400000 | (17u << 5) | rt);
        else e.Op(0xB9800000 | (17u << 5) | rt);
        return true;
    }
    if ((ins & 0x3B000000) == 0x18000000 && (ins & 0x04000000)) return false;
    e.Op(ins);
    return true;
}

bool Protect(uintptr_t addr, size_t len, int prot) {
    long page = sysconf(_SC_PAGESIZE);
    uintptr_t start = addr & ~static_cast<uintptr_t>(page - 1);
    uintptr_t end = (addr + len + page - 1) & ~static_cast<uintptr_t>(page - 1);
    return mprotect(reinterpret_cast<void*>(start), end - start, prot) == 0;
}

}

bool InlineHook(uintptr_t target, void* fn, void** original) {
    if (!target || !fn || (target & 3)) return false;
    const uint32_t* src = reinterpret_cast<const uint32_t*>(target);

    Emitter e;
    for (size_t i = 0; i < kStolen; ++i) {
        if (!Relocate(e, src[i], target + i * 4)) {
            Log("hook 0x%llx: unsupported instruction 0x%08x", static_cast<unsigned long long>(target), src[i]);
            return false;
        }
    }
    e.Jump(target + kPatchSize);

    size_t bytes = e.code.size() * 4;
    void* tramp = mmap(nullptr, bytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (tramp == MAP_FAILED) return false;
    std::memcpy(tramp, e.code.data(), bytes);
    if (mprotect(tramp, bytes, PROT_READ | PROT_EXEC) != 0) {
        munmap(tramp, bytes);
        return false;
    }
    __builtin___clear_cache(static_cast<char*>(tramp), static_cast<char*>(tramp) + bytes);

    uint32_t patch[4] = {kLdrX17Lit8, kBrX17, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(fn)), static_cast<uint32_t>(reinterpret_cast<uintptr_t>(fn) >> 32)};
    if (!Protect(target, kPatchSize, PROT_READ | PROT_WRITE | PROT_EXEC)) {
        munmap(tramp, bytes);
        return false;
    }
    if (original) *original = tramp;
    std::memcpy(reinterpret_cast<void*>(target), patch, kPatchSize);
    __builtin___clear_cache(reinterpret_cast<char*>(target), reinterpret_cast<char*>(target + kPatchSize));
    Protect(target, kPatchSize, PROT_READ | PROT_EXEC);
    return true;
}

}
