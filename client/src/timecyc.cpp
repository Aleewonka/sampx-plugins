#include "timecyc.h"
#include "downloader.h"
#include "protocol.h"
#include "util.h"

#include "plugin.h"
#include "CTimeCycle.h"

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

struct Column {
    std::function<void(int, float)> set;
    std::function<float(int)> get;
};

template <typename T>
Column Make(T* arr, float scale) {
    return {
        [arr, scale](int i, float v) {
            float s = std::round(v * scale);
            arr[i] = static_cast<T>(s);
        },
        [arr, scale](int i) { return static_cast<float>(arr[i]) / scale; },
    };
}

Column Skip() {
    return {[](int, float) {}, [](int) { return 0.0f; }};
}

std::vector<Column>& Columns() {
    using T = CTimeCycle;
    static std::vector<Column> cols = {
        Make(T::m_nAmbientRed, 1), Make(T::m_nAmbientGreen, 1), Make(T::m_nAmbientBlue, 1),
        Make(T::m_nAmbientRed_Obj, 1), Make(T::m_nAmbientGreen_Obj, 1), Make(T::m_nAmbientBlue_Obj, 1),
        Skip(), Skip(), Skip(),
        Make(T::m_nSkyTopRed, 1), Make(T::m_nSkyTopGreen, 1), Make(T::m_nSkyTopBlue, 1),
        Make(T::m_nSkyBottomRed, 1), Make(T::m_nSkyBottomGreen, 1), Make(T::m_nSkyBottomBlue, 1),
        Make(T::m_nSunCoreRed, 1), Make(T::m_nSunCoreGreen, 1), Make(T::m_nSunCoreBlue, 1),
        Make(T::m_nSunCoronaRed, 1), Make(T::m_nSunCoronaGreen, 1), Make(T::m_nSunCoronaBlue, 1),
        Make(T::m_fSunSize, 10), Make(T::m_fSpriteSize, 10), Make(T::m_fSpriteBrightness, 10),
        Make(T::m_nShadowStrength, 1), Make(T::m_nLightShadowStrength, 1), Make(T::m_nPoleShadowStrength, 1),
        Make(T::m_fFarClip, 1), Make(T::m_fFogStart, 1), Make(T::m_fLightsOnGroundBrightness, 10),
        Make(T::m_nLowCloudsRed, 1), Make(T::m_nLowCloudsGreen, 1), Make(T::m_nLowCloudsBlue, 1),
        Make(T::m_nFluffyCloudsBottomRed, 1), Make(T::m_nFluffyCloudsBottomGreen, 1), Make(T::m_nFluffyCloudsBottomBlue, 1),
        Make(T::m_fWaterRed, 1), Make(T::m_fWaterGreen, 1), Make(T::m_fWaterBlue, 1), Make(T::m_fWaterAlpha, 1),
        Make(T::m_fPostFx1Alpha, 1), Make(T::m_fPostFx1Red, 1), Make(T::m_fPostFx1Green, 1), Make(T::m_fPostFx1Blue, 1),
        Make(T::m_fPostFx2Alpha, 1), Make(T::m_fPostFx2Red, 1), Make(T::m_fPostFx2Green, 1), Make(T::m_fPostFx2Blue, 1),
        Make(T::m_fCloudAlpha, 1), Make(T::m_nHighLightMinIntensity, 1), Make(T::m_nWaterFogAlpha, 1),
        Make(T::m_nDirectionalMult, 100),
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
        for (int i = 0; i < kCells; ++i) g_backup[c][i] = cols[c].get(i);
}

void Restore() {
    if (!g_overridden || g_backup.empty()) return;
    auto& cols = Columns();
    for (size_t c = 0; c < cols.size(); ++c)
        for (int i = 0; i < kCells; ++i) cols[c].set(i, g_backup[c][i]);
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
            for (size_t c = 0; c < cols.size() && c < row.size(); ++c) cols[c].set(cell, row[c]);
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
