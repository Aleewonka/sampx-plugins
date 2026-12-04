#include "ui.h"
#include "downloader.h"
#include "protocol.h"
#include "samp_bridge.h"
#include "util.h"

#include "plugin.h"
#include "RenderWare.h"
#include "common.h"
#include "CFont.h"
#include "CRect.h"
#include "CSprite2d.h"
#include "CTimer.h"
#include "CTxdStore.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <unordered_map>
#include <vector>

namespace sx::ui {

namespace {

constexpr float kReferenceHeight = 1080.0f;
constexpr float kFontPixelsPerScale = 22.0f;

enum class Type { Panel, Text, Sprite, Button, Bar };
enum class Align { Left, Center, Right };

struct Tween {
    float from = 0.0f;
    float to = 0.0f;
    DWORD start = 0;
    DWORD duration = 0;
    bool active = false;
};

struct Element {
    int id = -1;
    int parent = -1;
    Type type = Type::Panel;
    float ax = 0, ay = 0, px = 0, py = 0, x = 0, y = 0, w = 0, h = 0;
    uint32_t color = 0x000000B4;
    uint32_t hoverColor = 0;
    uint32_t fillColor = 0xFFFFFFFF;
    std::string text;
    std::string txd;
    std::string tex;
    int font = 1;
    float textSize = 24.0f;
    Align align = Align::Left;
    bool shadow = true;
    bool outline = false;
    bool visible = true;
    bool clickable = false;
    float value = 0.0f;
    float alpha = 1.0f;
    Tween fade;
    CRect rect;
    bool hovered = false;
    size_t order = 0;
};

struct Sprite {
    std::unique_ptr<CSprite2d> sprite;
    int txdSlot = -1;
};

std::unordered_map<int, Element> g_elements;
std::unordered_map<std::string, Sprite> g_sprites;
std::unordered_map<std::string, int> g_txdSlots;
size_t g_order = 0;
bool g_cursor = false;
bool g_prevMouse = false;
int g_pressed = -1;
float g_mouseX = 0, g_mouseY = 0;

float Dp(float v) {
    return v * static_cast<float>(RsGlobal.maximumHeight) / kReferenceHeight;
}

CRGBA ToCRGBA(uint32_t rgba, float alpha) {
    auto a = static_cast<unsigned char>(std::clamp((rgba & 0xFF) * alpha, 0.0f, 255.0f));
    return CRGBA(static_cast<unsigned char>(rgba >> 24), static_cast<unsigned char>(rgba >> 16), static_cast<unsigned char>(rgba >> 8), a);
}

Type ParseType(const std::string& s) {
    if (s == "text") return Type::Text;
    if (s == "sprite") return Type::Sprite;
    if (s == "button") return Type::Button;
    if (s == "bar") return Type::Bar;
    return Type::Panel;
}

float Size(float v, float parentSize) {
    return v <= 1.0f ? v * parentSize : Dp(v);
}

CRect Layout(const Element& e, int depth = 0) {
    CRect parent(0.0f, 0.0f, static_cast<float>(RsGlobal.maximumWidth), static_cast<float>(RsGlobal.maximumHeight));
    if (e.parent >= 0 && depth < 16) {
        auto it = g_elements.find(e.parent);
        if (it != g_elements.end()) parent = Layout(it->second, depth + 1);
    }
    float pw = parent.right - parent.left;
    float ph = parent.bottom - parent.top;
    float w = Size(e.w, pw);
    float h = Size(e.h, ph);
    float left = parent.left + e.ax * pw + Dp(e.x) - e.px * w;
    float top = parent.top + e.ay * ph + Dp(e.y) - e.py * h;
    CRect r;
    r.left = left;
    r.top = top;
    r.right = left + w;
    r.bottom = top + h;
    return r;
}

float EffectiveAlpha(const Element& e, int depth = 0) {
    float a = e.alpha;
    if (e.parent >= 0 && depth < 16) {
        auto it = g_elements.find(e.parent);
        if (it != g_elements.end()) a *= EffectiveAlpha(it->second, depth + 1);
    }
    return a;
}

bool EffectiveVisible(const Element& e, int depth = 0) {
    if (!e.visible) return false;
    if (e.parent >= 0 && depth < 16) {
        auto it = g_elements.find(e.parent);
        if (it != g_elements.end()) return EffectiveVisible(it->second, depth + 1);
    }
    return true;
}

CSprite2d* GetSprite(const std::string& txd, const std::string& tex) {
    if (txd.empty() || tex.empty() || !dl::IsReady(txd)) return nullptr;
    std::string key = txd + "/" + tex;
    if (auto it = g_sprites.find(key); it != g_sprites.end()) return it->second.sprite.get();

    int slot;
    if (auto it = g_txdSlots.find(txd); it != g_txdSlots.end()) {
        slot = it->second;
    } else {
        std::string slotName = "sxui_" + std::to_string(g_txdSlots.size());
        slot = CTxdStore::FindTxdSlot(slotName.c_str());
        if (slot == -1) slot = CTxdStore::AddTxdSlot(slotName.c_str());
        if (slot < 0 || !CTxdStore::LoadTxd(slot, dl::PathOf(txd).c_str())) {
            g_sprites[key] = {};
            return nullptr;
        }
        CTxdStore::AddRef(slot);
        g_txdSlots[txd] = slot;
    }

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(slot);
    RwTexture* texture = RwTexDictionaryFindNamedTexture(RwTexDictionaryGetCurrent(), tex.c_str());
    CTxdStore::PopCurrentTxd();

    Sprite s;
    s.txdSlot = slot;
    if (texture) {
        texture->refCount++;
        s.sprite = std::make_unique<CSprite2d>();
        s.sprite->m_pTexture = texture;
    }
    auto* out = s.sprite.get();
    g_sprites[key] = std::move(s);
    return out;
}

void DrawText(const Element& e, const CRect& r, float alpha) {
    if (e.text.empty()) return;
    float scaleY = Dp(e.textSize) / kFontPixelsPerScale;
    CFont::SetBackground(false, false);
    CFont::SetProportional(true);
    CFont::SetFontStyle(static_cast<short>(std::clamp(e.font, 0, 3)));
    CFont::SetScale(scaleY * 0.5f, scaleY);
    CFont::SetColor(ToCRGBA(e.type == Type::Text ? e.color : e.fillColor, alpha));
    CFont::SetDropColor(CRGBA(0, 0, 0, static_cast<unsigned char>(255 * alpha)));
    CFont::SetDropShadowPosition(e.shadow ? 1 : 0);
    CFont::SetEdge(e.outline ? 1 : 0);
    float width = std::max(r.right - r.left, 1.0f);
    float y = r.top;
    if (e.type == Type::Button) y = r.top + ((r.bottom - r.top) - Dp(e.textSize)) * 0.5f;
    switch (e.align) {
    case Align::Left:
        CFont::SetOrientation(ALIGN_LEFT);
        CFont::SetWrapx(r.left + width);
        CFont::PrintString(r.left, y, e.text.c_str());
        break;
    case Align::Center:
        CFont::SetOrientation(ALIGN_CENTER);
        CFont::SetCentreSize(width);
        CFont::PrintString(r.left + width * 0.5f, y, e.text.c_str());
        break;
    case Align::Right:
        CFont::SetOrientation(ALIGN_RIGHT);
        CFont::PrintString(r.right, y, e.text.c_str());
        break;
    }
    CFont::DrawFonts();
}

void DrawElement(Element& e) {
    if (!EffectiveVisible(e)) return;
    float alpha = EffectiveAlpha(e);
    if (alpha <= 0.0f) return;
    CRect r = e.rect;
    CRect gtaRect(r.left, r.top, r.right, r.bottom);
    uint32_t bg = e.hovered && e.hoverColor ? e.hoverColor : e.color;

    switch (e.type) {
    case Type::Panel:
    case Type::Button:
        CSprite2d::DrawRect(gtaRect, ToCRGBA(bg, alpha));
        if (e.type == Type::Button) DrawText(e, r, alpha);
        break;
    case Type::Bar: {
        CSprite2d::DrawRect(gtaRect, ToCRGBA(bg, alpha));
        float v = std::clamp(e.value, 0.0f, 1.0f);
        CRect fill(r.left, r.top, r.left + (r.right - r.left) * v, r.bottom);
        CSprite2d::DrawRect(fill, ToCRGBA(e.fillColor, alpha));
        break;
    }
    case Type::Sprite:
        if (CSprite2d* s = GetSprite(e.txd, e.tex)) s->Draw(gtaRect, ToCRGBA(e.hovered && e.hoverColor ? e.hoverColor : e.fillColor, alpha));
        break;
    case Type::Text:
        DrawText(e, r, alpha);
        break;
    }
}

void SetProp(Element& e, const std::string& key, const std::string& value) {
    if (key == "ax") e.ax = ToFloat(value);
    else if (key == "ay") e.ay = ToFloat(value);
    else if (key == "px") e.px = ToFloat(value);
    else if (key == "py") e.py = ToFloat(value);
    else if (key == "x") e.x = ToFloat(value);
    else if (key == "y") e.y = ToFloat(value);
    else if (key == "w") e.w = ToFloat(value);
    else if (key == "h") e.h = ToFloat(value);
    else if (key == "color") e.color = ToRGBA(value);
    else if (key == "hover") e.hoverColor = ToRGBA(value, 0);
    else if (key == "fill") e.fillColor = ToRGBA(value);
    else if (key == "text") e.text = value;
    else if (key == "font") e.font = ToInt(value, 1);
    else if (key == "size") e.textSize = ToFloat(value, 24.0f);
    else if (key == "align") e.align = value == "c" ? Align::Center : value == "r" ? Align::Right : Align::Left;
    else if (key == "shadow") e.shadow = ToInt(value) != 0;
    else if (key == "outline") e.outline = ToInt(value) != 0;
    else if (key == "visible") e.visible = ToInt(value, 1) != 0;
    else if (key == "click") e.clickable = ToInt(value) != 0;
    else if (key == "value") e.value = ToFloat(value);
    else if (key == "alpha") e.alpha = std::clamp(ToFloat(value, 1.0f), 0.0f, 1.0f);
    else if (key == "parent") e.parent = ToInt(value, -1);
    else if (key == "txd") {
        e.txd = value;
        dl::WhenReady({value}, [] {});
    } else if (key == "tex") e.tex = value;
}

void Create(const Args& a) {
    int id = ToInt(Arg(a, 0), -1);
    if (id < 0) return;
    Element e;
    e.id = id;
    e.parent = ToInt(Arg(a, 1), -1);
    e.type = ParseType(Arg(a, 2));
    e.clickable = e.type == Type::Button;
    if (e.type == Type::Text) e.color = 0xFFFFFFFF;
    e.order = ++g_order;
    for (size_t i = 3; i + 1 < a.size(); i += 2) SetProp(e, a[i], a[i + 1]);
    g_elements[id] = std::move(e);
}

void Set(const Args& a) {
    auto it = g_elements.find(ToInt(Arg(a, 0), -1));
    if (it == g_elements.end()) return;
    for (size_t i = 1; i + 1 < a.size(); i += 2) SetProp(it->second, a[i], a[i + 1]);
}

void Destroy(int id) {
    std::vector<int> children;
    for (auto& [cid, c] : g_elements)
        if (c.parent == id) children.push_back(cid);
    for (int c : children) Destroy(c);
    g_elements.erase(id);
}

void Fade(const Args& a) {
    auto it = g_elements.find(ToInt(Arg(a, 0), -1));
    if (it == g_elements.end()) return;
    auto& t = it->second.fade;
    t.from = it->second.alpha;
    t.to = std::clamp(ToFloat(Arg(a, 1), 1.0f), 0.0f, 1.0f);
    t.duration = static_cast<DWORD>(std::max(ToInt(Arg(a, 2), 200), 1));
    t.start = GetTickCount();
    t.active = true;
}

void SetCursor(bool on) {
    if (g_cursor == on) return;
    g_cursor = on;
    samp::SetCursor(on);
    g_pressed = -1;
}

void ClearAll() {
    g_elements.clear();
    SetCursor(false);
}

void ReleaseSprites() {
    for (auto& [key, s] : g_sprites)
        if (s.sprite) s.sprite->Delete();
    g_sprites.clear();
    for (auto& [name, slot] : g_txdSlots) CTxdStore::RemoveRef(slot);
    g_txdSlots.clear();
}

void UpdateMouse() {
    HWND wnd = GetActiveWindow();
    POINT p;
    RECT rc;
    if (!wnd || !GetCursorPos(&p) || !ScreenToClient(wnd, &p) || !GetClientRect(wnd, &rc) || rc.right <= 0 || rc.bottom <= 0) return;
    g_mouseX = static_cast<float>(p.x) * RsGlobal.maximumWidth / rc.right;
    g_mouseY = static_cast<float>(p.y) * RsGlobal.maximumHeight / rc.bottom;
}

std::vector<Element*> Sorted() {
    std::vector<Element*> list;
    list.reserve(g_elements.size());
    for (auto& [id, e] : g_elements) list.push_back(&e);
    std::sort(list.begin(), list.end(), [](Element* l, Element* r) { return l->order < r->order; });
    return list;
}

}

void Init() {
    net::On("ui+", Create);
    net::On("ui=", Set);
    net::On("ui-", [](const Args& a) { Destroy(ToInt(Arg(a, 0), -1)); });
    net::On("uifade", Fade);
    net::On("uiclear", [](const Args&) { ClearAll(); });
    net::On("uicursor", [](const Args& a) { SetCursor(ToInt(Arg(a, 0)) != 0); });
    net::OnReset([] {
        ClearAll();
        ReleaseSprites();
    });
}

void Process() {
    if (g_elements.empty()) return;
    DWORD now = GetTickCount();
    for (auto& [id, e] : g_elements) {
        if (!e.fade.active) continue;
        float t = std::clamp(static_cast<float>(now - e.fade.start) / e.fade.duration, 0.0f, 1.0f);
        float k = t * t * (3.0f - 2.0f * t);
        e.alpha = e.fade.from + (e.fade.to - e.fade.from) * k;
        if (t >= 1.0f) e.fade.active = false;
    }

    if (!g_cursor) return;
    UpdateMouse();
    auto list = Sorted();
    int hit = -1;
    for (auto* e : list) {
        e->rect = Layout(*e);
        e->hovered = false;
    }
    for (auto it = list.rbegin(); it != list.rend(); ++it) {
        Element* e = *it;
        if (!e->clickable || !EffectiveVisible(*e) || EffectiveAlpha(*e) <= 0.05f) continue;
        if (g_mouseX >= e->rect.left && g_mouseX <= e->rect.right && g_mouseY >= e->rect.top && g_mouseY <= e->rect.bottom) {
            e->hovered = true;
            hit = e->id;
            break;
        }
    }

    bool down = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
    if (down && !g_prevMouse) g_pressed = hit;
    if (!down && g_prevMouse) {
        if (g_pressed >= 0 && g_pressed == hit) net::Send("ui|click|" + std::to_string(hit));
        g_pressed = -1;
    }
    g_prevMouse = down;
}

void Render() {
    if (g_elements.empty()) return;
    for (auto* e : Sorted()) {
        if (!g_cursor) e->rect = Layout(*e);
        DrawElement(*e);
    }
    CFont::SetOrientation(ALIGN_LEFT);
    CFont::SetDropShadowPosition(0);
    CFont::SetEdge(0);
}

void OnDeviceReset() {
    for (auto& [id, e] : g_elements) e.rect = Layout(e);
}

void Shutdown() {
    g_elements.clear();
    ReleaseSprites();
}

}
