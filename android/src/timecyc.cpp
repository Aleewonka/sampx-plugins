#include "timecyc.h"
#include "downloader.h"
#include "gta.h"
#include "protocol.h"
#include "util.h"

#include <cmath>
#include <fstream>
#include <functional>
#include <sstream>
#include <vector>

namespace sx::timecyc {

namespace {

constexpr int kHours = 8;
constexpr int kWeathers = 23;
constexpr int kCells = kHours * kWeathers;

enum class Type { U8, S8, S16 };

struct Column {
    void* arr = nullptr;
    Type type = Type::U8;
    float scale = 1.0f;

    void Set(int i, float v) const {
        if (!arr) return;
        float s = std::round(v * scale);
        switch (type) {
        case Type::U8: static_cast<uint8_t*>(arr)[i] = static_cast<uint8_t>(s); break;
        case Type::S8: static_cast<int8_t*>(arr)[i] = static_cast<int8_t>(s); break;
        case Type::S16: static_cast<int16_t*>(arr)[i] = static_cast<int16_t>(s); break;
        }
    }

    float Get(int i) const {
        if (!arr) return 0.0f;
        switch (type) {
        case Type::U8: return static_cast<uint8_t*>(arr)[i] / scale;
        case Type::S8: return static_cast<int8_t*>(arr)[i] / scale;
        default: return static_cast<int16_t*>(arr)[i] / scale;
        }
    }
};

Column Col(const char* name, Type type = Type::U8, float scale = 1.0f) {
    Column c;
    c.arr = reinterpret_cast<void*>(gta::Sym(gta::Member("CTimeCycle", name, "E")));
    c.type = type;
    c.scale = scale;
    if (!c.arr) Log("timecyc: missing CTimeCycle::%s", name);
    return c;
}

Column Skip() {
    return {};
}

std::vector<Column>& Columns() {
    static std::vector<Column> cols = {
        Col("m_nAmbientRed"), Col("m_nAmbientGreen"), Col("m_nAmbientBlue"),
        Col("m_nAmbientRed_Obj"), Col("m_nAmbientGreen_Obj"), Col("m_nAmbientBlue_Obj"),
        Skip(), Skip(), Skip(),
        Col("m_nSkyTopRed"), Col("m_nSkyTopGreen"), Col("m_nSkyTopBlue"),
        Col("m_nSkyBottomRed"), Col("m_nSkyBottomGreen"), Col("m_nSkyBottomBlue"),
        Col("m_nSunCoreRed"), Col("m_nSunCoreGreen"), Col("m_nSunCoreBlue"),
        Col("m_nSunCoronaRed"), Col("m_nSunCoronaGreen"), Col("m_nSunCoronaBlue"),
        Col("m_fSunSize", Type::S8, 10), Col("m_fSpriteSize", Type::S8, 10), Col("m_fSpriteBrightness", Type::S8, 10),
        Col("m_nShadowStrength"), Col("m_nLightShadowStrength"), Col("m_nPoleShadowStrength"),
        Col("m_fFarClip", Type::S16), Col("m_fFogStart", Type::S16), Col("m_fLightsOnGroundBrightness", Type::U8, 10),
        Col("m_nLowCloudsRed"), Col("m_nLowCloudsGreen"), Col("m_nLowCloudsBlue"),
        Col("m_nFluffyCloudsBottomRed"), Col("m_nFluffyCloudsBottomGreen"), Col("m_nFluffyCloudsBottomBlue"),
        Col("m_fWaterRed"), Col("m_fWaterGreen"), Col("m_fWaterBlue"), Col("m_fWaterAlpha"),
        Col("m_fPostFx1Alpha"), Col("m_fPostFx1Red"), Col("m_fPostFx1Green"), Col("m_fPostFx1Blue"),
        Col("m_fPostFx2Alpha"), Col("m_fPostFx2Red"), Col("m_fPostFx2Green"), Col("m_fPostFx2Blue"),
        Col("m_fCloudAlpha"), Col("m_nHighLightMinIntensity"), Col("m_nWaterFogAlpha"),
        Col("m_nDirectionalMult", Type::U8, 100),
    };
    return cols;
}

std::vector<std::vector<float>> g_backup;
bool g_overridden = false;

void Backup() {
    if (!g_backup.empty()) return;
    auto& cols = Columns();
    g_backup.assign(cols.size(), std::vector<float>(kCells));
    for (size_t c = 0; c < cols.size(); ++c)
        for (int i = 0; i < kCells; ++i) g_backup[c][i] = cols[c].Get(i);
}

void Restore() {
    if (!g_overridden || g_backup.empty()) return;
    auto& cols = Columns();
    for (size_t c = 0; c < cols.size(); ++c)
        for (int i = 0; i < kCells; ++i) cols[c].Set(i, g_backup[c][i]);
    g_overridden = false;
    Log("timecyc restored");
}

bool Apply(const std::string& path) {
    std::ifstream in(path);
    if (!in) return false;
    std::vector<std::vector<float>> rows;
    std::string line;
    while (std::getline(in, line) && rows.size() < kCells) {
        size_t start = line.find_first_not_of(" \t\r");
        if (start == std::string::npos || line.compare(start, 2, "//") == 0) continue;
        std::istringstream ss(line);
        std::vector<float> row;
        float v;
        while (ss >> v) row.push_back(v);
        if (row.size() >= 40) rows.push_back(std::move(row));
    }
    if (rows.size() != kCells) {
        Log("timecyc invalid: %u rows", static_cast<unsigned>(rows.size()));
        return false;
    }
    Backup();
    auto& cols = Columns();
    for (int w = 0; w < kWeathers; ++w) {
        for (int h = 0; h < kHours; ++h) {
            const auto& row = rows[w * kHours + h];
            int cell = h * kWeathers + w;
            for (size_t c = 0; c < cols.size() && c < row.size(); ++c) cols[c].Set(cell, row[c]);
        }
    }
    g_overridden = true;
    Log("timecyc applied: %s", path.c_str());
    return true;
}

}

void Init() {
    net::On("tcyc", [](const Args& a) {
        std::string file = Arg(a, 0);
        if (file.empty()) {
            Restore();
            return;
        }
        dl::WhenReady({file}, [file] { Apply(dl::PathOf(file)); });
    });
    net::OnReset(Restore);
}

}
