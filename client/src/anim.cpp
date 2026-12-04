#include "anim.h"
#include "downloader.h"
#include "protocol.h"
#include "samp_bridge.h"
#include "util.h"

#include "plugin.h"
#include "common.h"
#include "CAnimBlendAssociation.h"
#include "CAnimBlock.h"
#include "CAnimManager.h"
#include "CPed.h"

#include <cstdio>
#include <cstring>
#include <unordered_map>

namespace sx::anim {

namespace {

struct IfpFile {
    std::string block;
    bool loaded = false;
    bool requested = false;
};

std::unordered_map<std::string, IfpFile> g_files;

std::string ReadBlockName(const std::string& path) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return {};
    char header[64]{};
    size_t n = std::fread(header, 1, sizeof(header), f);
    std::fclose(f);
    if (n < 32) return {};
    if (std::memcmp(header, "ANP3", 4) == 0) return std::string(header + 8, strnlen(header + 8, 24));
    if (std::memcmp(header, "ANPK", 4) == 0 && std::memcmp(header + 8, "INFO", 4) == 0)
        return std::string(header + 20, strnlen(header + 20, sizeof(header) - 20));
    return {};
}

bool Load(const std::string& file, IfpFile& entry) {
    std::string path = dl::PathOf(file);
    std::string block = ReadBlockName(path);
    if (block.empty()) {
        Log("ifp header invalid: %s", file.c_str());
        return false;
    }
    if (block.size() > 15) block.resize(15);
    CAnimBlock* existing = CAnimManager::GetAnimationBlock(block.c_str());
    if (!existing || !existing->bLoaded) {
        RwStream* stream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, const_cast<char*>(path.c_str()));
        if (!stream) return false;
        CAnimManager::LoadAnimFile(stream, true, nullptr);
        RwStreamClose(stream, nullptr);
    }
    int index = CAnimManager::GetAnimationBlockIndex(block.c_str());
    if (index < 0) return false;
    CAnimManager::AddAnimBlockRef(index);
    entry.block = block;
    entry.loaded = true;
    Log("ifp %s loaded as block %s", file.c_str(), block.c_str());
    return true;
}

void PlayOnPlayer(const Args& a) {
    CPed* ped = samp::PlayerPed(ToInt(Arg(a, 0), -1));
    if (!ped || !ped->m_pRwClump) return;
    CAnimBlendHierarchy* hier = Find(Arg(a, 1), Arg(a, 2));
    if (!hier) return;
    int flags = ANIMATION_STARTED;
    if (ToInt(Arg(a, 3), 0)) flags |= ANIMATION_LOOPED;
    else flags |= ANIMATION_FREEZE_LAST_FRAME;
    if (ToInt(Arg(a, 4), 0)) flags |= ANIMATION_PARTIAL;
    float delta = ToFloat(Arg(a, 5), 4.0f);
    CAnimManager::BlendAnimation(ped->m_pRwClump, hier, flags, delta);
}

void StopOnPlayer(const Args& a) {
    CPed* ped = samp::PlayerPed(ToInt(Arg(a, 0), -1));
    if (!ped || !ped->m_pRwClump) return;
    for (auto* assoc = RpAnimBlendClumpGetFirstAssociation(ped->m_pRwClump); assoc;) {
        auto* next = RpAnimBlendGetNextAssociation(assoc);
        if (assoc->m_nFlags & ANIMATION_STARTED) assoc->SetBlendTo(0.0f, -4.0f);
        assoc = next;
    }
}

}

void Require(const std::string& ifpFile) {
    if (ifpFile.empty()) return;
    auto& entry = g_files[ifpFile];
    if (entry.requested) return;
    entry.requested = true;
    dl::WhenReady({ifpFile}, [ifpFile] {
        auto it = g_files.find(ifpFile);
        if (it != g_files.end() && !it->second.loaded) Load(ifpFile, it->second);
    });
}

CAnimBlendHierarchy* Find(const std::string& ifpFile, const std::string& animName) {
    auto it = g_files.find(ifpFile);
    if (it == g_files.end() || !it->second.loaded) return nullptr;
    CAnimBlock* block = CAnimManager::GetAnimationBlock(it->second.block.c_str());
    if (!block) return nullptr;
    return CAnimManager::GetAnimation(animName.c_str(), block);
}

void Init() {
    net::On("ifp", [](const Args& a) { Require(Arg(a, 0)); });
    net::On("anim", PlayOnPlayer);
    net::On("animstop", StopOnPlayer);
    net::OnReset([] {
        for (auto& [name, f] : g_files) f.requested = f.loaded;
    });
}

}
