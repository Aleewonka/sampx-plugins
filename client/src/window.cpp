#include "window.h"
#include "util.h"

#include "safetyhook.hpp"

#include <windows.h>

#include <cstdio>
#include <cstdlib>

namespace sx::window {

namespace {

constexpr uintptr_t kSelectVideoMode = 0x7462D1;
constexpr uintptr_t kCurrentVideoMode = 0x8D6220;
constexpr uintptr_t kPsGlobal = 0xC17054;
constexpr uintptr_t kMaximumWidth = 0xC17044;
constexpr uintptr_t kMaximumHeight = 0xC17048;

SafetyHookMid g_selectHook;
RECT g_rect{};

bool ParseLayout(const char* value, RECT& out) {
    int a = 0, b = 0, c = 0, d = 0;
    int n = std::sscanf(value, "%d,%d,%d,%d", &a, &b, &c, &d);
    if (n == 4 && c > 0 && d > 0) {
        out = {a, b, a + c, b + d};
        return true;
    }
    if (n != 2 || b < 1 || a < 0 || a >= b) return false;
    RECT work{};
    SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0);
    int width = (work.right - work.left) / b;
    out = {work.left + width * a, work.top, work.left + width * (a + 1), work.bottom};
    return true;
}

void OnSelectVideoMode(SafetyHookContext& ctx) {
    *reinterpret_cast<int*>(ctx.esp + 4) = 0;
    *reinterpret_cast<int*>(kCurrentVideoMode) = 0;

    HWND hwnd = **reinterpret_cast<HWND**>(kPsGlobal);
    int width = g_rect.right - g_rect.left;
    int height = g_rect.bottom - g_rect.top;
    if (hwnd) {
        SetWindowLongA(hwnd, GWL_STYLE, WS_POPUP | WS_VISIBLE | WS_CLIPSIBLINGS);
        SetWindowPos(hwnd, HWND_TOP, g_rect.left, g_rect.top, width, height, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    }
    *reinterpret_cast<int*>(kMaximumWidth) = width;
    *reinterpret_cast<int*>(kMaximumHeight) = height;
    Log("windowed mode %dx%d at %d,%d", width, height, g_rect.left, g_rect.top);
}

}

void Init() {
    const char* value = std::getenv("SAMPX_WINDOW");
    if (!value || !*value) return;
    if (!ParseLayout(value, g_rect)) {
        Log("SAMPX_WINDOW ignored: '%s'", value);
        return;
    }
    g_selectHook = safetyhook::create_mid(reinterpret_cast<void*>(kSelectVideoMode), OnSelectVideoMode);
    Log("windowed hook %s", g_selectHook ? "installed" : "failed");
}

}
