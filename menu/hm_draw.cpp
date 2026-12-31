#include "hm_draw.h"

#include <algorithm>
#include <cmath>

#include "imgui.h"
#include "hm_text.h"

namespace hm {
namespace {

const unsigned char kTitle[] = {
#include "fonts/title.inc"
};
const unsigned char kText[] = {
#include "fonts/text.inc"
};

constexpr float PI = 3.14159265f;
constexpr ImU32 rgb(unsigned c, int a = 255) { return IM_COL32(c >> 16 & 255, c >> 8 & 255, c & 255, a); }
/* the colours of the game's main menu */
constexpr ImU32 LINE = rgb(0x120c02), OLIVE = rgb(0x767009), OLIVE_HI = rgb(0x9a9318), OLIVE_LO = rgb(0x514c04),
                BRASS = rgb(0x8c5a08), BRASS_HI = rgb(0xc08a26), BRASS_LO = rgb(0x4e2f02), SLOT = rgb(0x111a09),
                PALE = rgb(0xecec9c), MUTED = rgb(0xb4b466), DIM = rgb(0x6f7348), PLATE = rgb(0x2f3d5c), PLATE_HI = rgb(0x52648c),
                LAMP = rgb(0x1fe01f), LAMP_OFF = rgb(0x145214), RED = rgb(0x8f1d10), CREAM = rgb(0xf5efd2), HELP = rgb(0xf0e8c0);

std::vector<std::string> cut;

struct Painter {
    ImDrawList *d;
    Fonts f;
    float s, ox, oy;

    ImVec2 p(float x, float y) const { return {ox + x * s, oy + y * s}; }
    float width(ImFont *font, const std::string &t) const { return font->CalcTextSizeA(font->FontSize, FLT_MAX, 0, t.c_str()).x / s; }

    /* cut with three dots when it is wider than max */
    std::string fit(ImFont *font, const std::string &t, float max) const {
        if (width(font, t) <= max) return t;
        cut.push_back(t);
        size_t n = t.size();
        while (n > 0) {
            do n--; while (n > 0 && (t[n] & 0xC0) == 0x80);
            const std::string shorter = t.substr(0, n) + "\xE2\x80\xA6";
            if (width(font, shorter) <= max) return shorter;
        }
        return "";
    }
    /* y is the middle of the line */
    void text(ImFont *font, float x, float y, ImU32 c, const std::string &t, float max, float align = 0, float shadow = 0) const {
        const std::string u = fit(font, t, max);
        const ImVec2 at = p(x - width(font, u) * align, y);
        const ImVec2 q{std::round(at.x), std::round(at.y - font->FontSize * .5f)};
        if (shadow > 0) d->AddText(font, font->FontSize, {q.x + shadow * s, q.y + shadow * s}, LINE, u.c_str());
        d->AddText(font, font->FontSize, q, c, u.c_str());
    }
    void wrapped(ImFont *font, float x, float y, ImU32 c, const std::string &t, float max, int lines, float align = 0) const {
        const float pitch = font->FontSize * 1.12f / s;
        const char *at = t.c_str(), *end = at + t.size();
        for (int i = 0; i < lines && at < end; i++) {
            const char *next = i == lines - 1 ? end : font->CalcWordWrapPositionA(1, at, end, max * s);
            text(font, x, y + i * pitch, c, std::string(at, next), max + 1, align, 1.5f);
            for (at = next; at < end && *at == ' ';) at++;
        }
    }

    void box(float x, float y, float w, float h, ImU32 c, float r = 0) const { d->AddRectFilled(p(x, y), p(x + w, y + h), c, r * s); }
    void frame(float x, float y, float w, float h, ImU32 c, float r, float t) const { d->AddRect(p(x, y), p(x + w, y + h), c, r * s, 0, t * s); }
    void dot(float x, float y, float r, ImU32 c) const { d->AddCircleFilled(p(x, y), r * s, c); }
    void ring(float x, float y, float r, ImU32 c, float t) const { d->AddCircle(p(x, y), r * s, c, 0, t * s); }
    void line(float x, float y, float x2, float y2, ImU32 c, float t) const { d->AddLine(p(x, y), p(x2, y2), c, t * s); }
    void tri(float x, float y, float x2, float y2, float x3, float y3, ImU32 c) const { d->AddTriangleFilled(p(x, y), p(x2, y2), p(x3, y3), c); }
    void arrow(float x, float y, float size, int dir, ImU32 c) const { tri(x - dir * size * .5f, y - size * .6f, x + dir * size * .5f, y, x - dir * size * .5f, y + size * .6f, c); }

    void screw(float x, float y) const {
        dot(x, y, 6, LINE);
        dot(x, y, 4.5f, BRASS_HI);
        line(x - 3, y + 2, x + 3, y - 2, LINE, 1.6f);
    }
    /* a sheet of painted tin with cut corners */
    void plate(float x, float y, float w, float h, float cut_, ImU32 face, ImU32 hi, ImU32 lo, bool screws = true) const {
        const auto shape = [&](float in, ImU32 c, float dy) {
            const float a = cut_ - in * .4f;
            const ImVec2 pts[] = {p(x + in + a, y + in + dy), p(x + w - in - a, y + in + dy), p(x + w - in, y + in + a + dy), p(x + w - in, y + h - in - a + dy),
                                  p(x + w - in - a, y + h - in + dy), p(x + in + a, y + h - in + dy), p(x + in, y + h - in - a + dy), p(x + in, y + in + a + dy)};
            d->AddConvexPolyFilled(pts, 8, c);
        };
        shape(-4, rgb(0x000000, 90), 8);
        shape(-2, LINE, 0);
        shape(0, hi, 0);
        shape(3, lo, 1);
        shape(5, face, 0);
        if (!screws) return;
        for (float sx : {x + 14, x + w - 14})
            for (float sy : {y + 14, y + h - 14}) screw(sx, sy);
    }
    /* a bronze tube with rounded ends */
    void capsule(float x, float y, float w, float h, ImU32 face, ImU32 hi, ImU32 lo) const {
        box(x - 2, y - 2, w + 4, h + 4, LINE, h / 2 + 2);
        box(x, y, w, h, lo, h / 2);
        box(x, y, w, h - 4, face, h / 2 - 2);
        box(x + h * .3f, y + 3, w - h * .6f, h * .16f, hi, h * .08f);
    }
    void lamp(float x, float y, float r, bool lit) const {
        if (lit) dot(x, y, r * 2.1f, rgb(0x1fe01f, 45));
        dot(x, y, r + 3, LINE);
        dot(x, y, r + 1.5f, BRASS);
        dot(x, y, r, lit ? LAMP : LAMP_OFF);
        dot(x - r * .3f, y - r * .3f, r * .28f, rgb(0xffffff, lit ? 200 : 60));
    }
    void gear(float x, float y, float r, int teeth, float turn, ImU32 face, ImU32 edge) const {
        const float step = 2 * PI / teeth;
        const auto at = [&](float a, float radius) { return p(x + std::cos(a) * radius, y + std::sin(a) * radius); };
        for (int i = 0; i < teeth; i++) {
            const float a = turn + i * step;
            const ImVec2 tooth[] = {at(a - step * .32f, r * .8f), at(a - step * .18f, r), at(a + step * .18f, r), at(a + step * .32f, r * .8f)};
            d->AddConvexPolyFilled(tooth, 4, face);
            d->AddPolyline(tooth, 4, edge, 0, 2 * s);
        }
        dot(x, y, r * .84f, face);
        ring(x, y, r * .84f, edge, 2);
        ring(x, y, r * .62f, edge, 3);
        for (int i = 0; i < 5; i++) {
            const float a = turn + i * 2 * PI / 5;
            d->AddCircleFilled(at(a, r * .42f), r * .11f * s, edge);
        }
        dot(x, y, r * .2f, edge);
        dot(x, y, r * .13f, face);
    }
};

unsigned hash(unsigned n) {
    n = (n ^ 61) ^ (n >> 16);
    n *= 9;
    n ^= n >> 4;
    n *= 0x27d4eb2d;
    return n ^ (n >> 15);
}

/* Planks of dark wood, over the whole window. Always the same ones. */
void wood(const Painter &q, const View &v) {
    const float s = q.s;
    const float left = -q.ox / s, right = (v.w - q.ox) / s, top = -q.oy / s, bottom = (v.h - q.oy) / s;
    const float wide = 118;
    for (int i = (int)std::floor(left / wide); i * wide < right; i++) {
        const unsigned h = hash((unsigned)(i + 500));
        const float x = i * wide;
        const int k = (int)(h % 14);
        q.box(x, top, wide + 1, bottom - top, IM_COL32(58 + k, 36 + k * 2 / 3, 17 + k / 3, 255));
        for (int g = 0; g < 7; g++) {
            const unsigned u = hash(h + g * 77);
            float px = x + 8 + (u % 100), py = top;
            const float bend = 3 + (u >> 8) % 7, phase = (u >> 16) % 628 / 100.f;
            ImVec2 pts[25];
            for (int n = 0; n < 25; n++) {
                pts[n] = q.p(px + bend * std::sin(phase + n * .42f), py);
                py += (bottom - top) / 24;
            }
            q.d->AddPolyline(pts, 25, IM_COL32(30, 16, 5, 70 + (int)(u % 60)), 0, (1 + (u >> 5) % 2) * s);
        }
        q.box(x, top, 3, bottom - top, rgb(0x140a02, 210));
        q.box(x + 3, top, 2, bottom - top, rgb(0xa0703a, 40));
        for (float y : {34.f, 690.f}) q.screw(x + wide / 2, y);
    }
}

void vignette(const Painter &q, const View &v) {
    const ImU32 none = rgb(0x000000, 0), dark = rgb(0x000000, 170);
    const float w = v.w * .28f, h = v.h * .3f;
    q.d->AddRectFilledMultiColor({0, 0}, {w, v.h}, dark, none, none, dark);
    q.d->AddRectFilledMultiColor({v.w - w, 0}, {v.w, v.h}, none, dark, dark, none);
    q.d->AddRectFilledMultiColor({0, 0}, {v.w, h}, dark, dark, none, none);
    q.d->AddRectFilledMultiColor({0, v.h - h}, {v.w, v.h}, none, none, dark, dark);
}

void background(const Painter &q, const View &v) {
    const float t = (float)v.time;
    if (v.in_game) {
        q.d->AddRectFilled({0, 0}, {v.w, v.h}, rgb(0x140d04, 178));
        vignette(q, v);
    } else {
        wood(q, v);
        vignette(q, v);
    }
    const int a = v.in_game ? 110 : 255;
    const float left = -q.ox / q.s, right = (v.w - q.ox) / q.s;
    q.gear(left + 8, 662, 92, 14, t * .12f, rgb(0x6f4a0c, a), rgb(0x2a1903, a));
    q.gear(left + 122, 726, 52, 9, -t * .2f, rgb(0x767009, a), rgb(0x2a2702, a));
    q.gear(right - 6, 70, 80, 13, -t * .1f, rgb(0x767009, a), rgb(0x2a2702, a));
    q.gear(right - 104, 8, 44, 8, t * .18f, rgb(0x6f4a0c, a), rgb(0x2a1903, a));
}

/* FRONT and SCHWEINE in the red of the game's title, stencilled */
void logo(const Painter &q, float x, float y, bool large) {
    ImFont *f = large ? q.f.logo : q.f.logo_small;
    const std::string t = "FRONTSCHWEINE";
    const float r = large ? 4.5f : 2.5f;
    const ImVec2 at = q.p(x, y);
    const ImVec2 base{std::round(at.x), std::round(at.y - f->FontSize * .5f)};
    for (int i = 0; i < 16; i++) {
        const float a = i * PI / 8;
        q.d->AddText(f, f->FontSize, {base.x + std::cos(a) * r * 1.8f * q.s, base.y + std::sin(a) * r * 1.8f * q.s + r * q.s}, LINE, t.c_str());
    }
    for (int i = 0; i < 16; i++) {
        const float a = i * PI / 8;
        q.d->AddText(f, f->FontSize, {base.x + std::cos(a) * r * q.s, base.y + std::sin(a) * r * q.s}, CREAM, t.c_str());
    }
    q.d->AddText(f, f->FontSize, base, rgb(0xb42318), t.c_str());
}

void nameplate(const Painter &q, float x, float y, float w, float h, const std::string &t, ImFont *f) {
    q.box(x - 7, y - 7, w + 14, h + 14, LINE, 10);
    q.box(x - 5, y - 5, w + 10, h + 10, OLIVE_HI, 9);
    q.box(x - 2, y - 2, w + 4, h + 4, LINE, 7);
    q.box(x, y, w, h, PLATE, 6);
    q.box(x + 8, y + 3, w - 16, 3, PLATE_HI, 2);
    q.text(f, x + w / 2, y + h / 2, rgb(0xd8dc98), t, w - 20, .5f, 2);
}

/* A pig with a helmet in the middle of a great wheel. */
void emblem(const Painter &q, float x, float y, double time) {
    const float t = (float)time;
    q.gear(x - 168, y + 150, 74, 11, -t * .2f, BRASS, BRASS_LO);
    q.gear(x + 176, y - 130, 62, 10, t * .24f, OLIVE, OLIVE_LO);
    q.gear(x, y, 196, 22, t * .08f, OLIVE, OLIVE_LO);
    q.dot(x, y, 150, LINE);
    q.dot(x, y, 146, BRASS_HI);
    q.dot(x, y, 138, BRASS);
    q.dot(x, y, 124, LINE);
    q.dot(x, y, 120, rgb(0x5a140a));
    q.dot(x - 8, y - 10, 100, RED);
    for (int i = 0; i < 12; i++) {
        const float a = i * PI / 6 + PI / 12;
        q.screw(x + std::cos(a) * 131, y + std::sin(a) * 131);
    }
    const ImU32 skin = rgb(0xe39a86), shade = rgb(0xb86a5a), ink = LINE;
    for (int d : {-1, 1}) {                                          /* ears */
        q.tri(x + d * 46, y - 40, x + d * 112, y - 26, x + d * 78, y + 28, ink);
        q.tri(x + d * 52, y - 34, x + d * 104, y - 23, x + d * 76, y + 18, skin);
        q.tri(x + d * 62, y - 26, x + d * 94, y - 19, x + d * 76, y + 6, shade);
    }
    q.dot(x, y + 14, 77, ink);
    q.dot(x, y + 14, 73, skin);
    for (int d : {-1, 1}) {                                          /* eyes and brows */
        q.dot(x + d * 28, y - 2, 13, ink);
        q.dot(x + d * 28, y - 2, 11, CREAM);
        q.dot(x + d * 25, y + 1, 5, ink);
        q.line(x + d * 45, y - 22, x + d * 13, y - 10, ink, 7);
    }
    q.d->AddEllipseFilled(q.p(x, y + 40), {39 * q.s, 29 * q.s}, ink);          /* snout */
    q.d->AddEllipseFilled(q.p(x, y + 39), {36 * q.s, 26 * q.s}, rgb(0xf0b2a0));
    for (int d : {-1, 1}) q.d->AddEllipseFilled(q.p(x + d * 13, y + 39), {7 * q.s, 11 * q.s}, rgb(0x6a2a22));
    q.line(x - 24, y + 76, x + 24, y + 73, ink, 5);
    const auto dome = [&](float r, float dy, ImU32 c) {              /* the helmet */
        q.d->PathArcTo(q.p(x, y - 14 + dy), r * q.s, PI, 2 * PI, 32);
        q.d->PathFillConvex(c);
    };
    dome(84, 0, ink);
    dome(80, -1, OLIVE);
    dome(62, -8, OLIVE_HI);
    dome(54, -4, OLIVE);
    q.box(x - 98, y - 20, 196, 15, ink, 7);
    q.box(x - 95, y - 18, 190, 10, OLIVE_LO, 5);
    ImVec2 star[10];
    for (int i = 0; i < 10; i++) {
        const float a = -PI / 2 + i * PI / 5, r = i % 2 ? 9.f : 22.f;
        star[i] = q.p(x + std::cos(a) * r, y - 55 + std::sin(a) * r);
    }
    q.d->AddConcavePolyFilled(star, 10, CREAM);
}

/* ---- inputs */

/* the four face buttons of a PlayStation pad are drawn, not written */
bool symbol(const Painter &q, const std::string &input, float x, float y, float r, ImU32 c) {
    if (input == "a") {
        q.line(x - r, y - r, x + r, y + r, c, 2.6f);
        q.line(x + r, y - r, x - r, y + r, c, 2.6f);
    } else if (input == "b") {
        q.ring(x, y, r * 1.1f, c, 2.4f);
    } else if (input == "x") {
        q.frame(x - r, y - r, 2 * r, 2 * r, c, 0, 2.4f);
    } else if (input == "y") {
        q.d->AddTriangle(q.p(x, y - r * 1.2f), q.p(x + r * 1.2f, y + r * .9f), q.p(x - r * 1.2f, y + r * .9f), c, 2.4f * q.s);
    } else {
        return false;
    }
    return true;
}

/* ---- the line at the bottom */

enum class Sign { Accept, Back, Change, Pages, Clear };

float key_sign(const Painter &q, const View &v, Device dev, Sign sign, float right, float y) {
    const bool pad = dev == Device::Gamepad;
    std::string t, glyph;
    float w = 28;
    if (sign == Sign::Change) w = 46;
    else if (sign == Sign::Pages) t = pad ? (v.pad == Pad::PlayStation ? "L1 R1" : v.pad == Pad::Nintendo ? "L R" : "LB RB") : "Q E";
    else if (!pad) t = sign == Sign::Accept ? T(Text::KeyEnter) : sign == Sign::Back ? "Esc" : (language() == Lang::De ? "Entf" : "Del");
    else {
        glyph = sign == Sign::Accept ? "a" : sign == Sign::Back ? "b" : "x";
        if (v.pad == Pad::Xbox) t = sign == Sign::Accept ? "A" : sign == Sign::Back ? "B" : "X";
        if (v.pad == Pad::Nintendo) t = sign == Sign::Accept ? "B" : sign == Sign::Back ? "A" : "Y";
    }
    if (!t.empty()) w = std::max(w, q.width(q.f.small, t) + 18);
    q.box(right - w - 1.5f, y - 14.5f, w + 3, 29, LINE, 14);
    q.box(right - w, y - 13, w, 26, PALE, 13);
    const float cx = right - w / 2;
    if (sign == Sign::Change) {
        q.arrow(cx - 9, y, 11, -1, LINE);
        q.arrow(cx + 9, y, 11, 1, LINE);
    } else if (t.empty()) {
        symbol(q, glyph, cx, y, 5.5f, LINE);
    } else {
        q.text(q.f.small, cx, y - .5f, LINE, t, w, .5f);
    }
    return w;
}

void text_button(const Painter &q, const Menu &m, const Rect &r, const std::string &t, Press press, std::vector<Button> &out) {
    const bool over = m.over(r);
    q.capsule(r.x, r.y, r.w, r.h, over ? BRASS_HI : BRASS, over ? CREAM : BRASS_HI, BRASS_LO);
    q.text(q.f.small, r.x + r.w / 2, r.y + r.h / 2 - 2, over ? rgb(0xffffff) : PALE, t, r.w - 8, .5f, 1.5f);
    out.push_back({press, r});
}

void foot(const Painter &q, const Menu &m, const View &v, std::vector<Button> &buttons) {
    q.d->AddRectFilled({0, q.oy + 674 * q.s}, {v.w, v.h}, rgb(0x0b0701, 215));
    q.d->AddRectFilled({0, q.oy + 674 * q.s}, {v.w, q.oy + 676 * q.s}, BRASS);
    const Screen &s = m.screen();
    const float y = 697;
    const Cursor c = m.cursor();
    const Row *row = c.zone == Zone::Rows && c.index >= 0 && c.index < (int)s.rows.size() ? &s.rows[c.index] : nullptr;
    std::vector<std::pair<Sign, Text>> hints;   /* from the right */
    if (s.start ? v.in_game : m.depth() > 1) hints.push_back({Sign::Back, s.start ? Text::HintResume : Text::HintBack});
    if (row && (row->kind == Kind::Choice || row->kind == Kind::Switch)) hints.push_back({Sign::Change, Text::HintChange});
    else hints.push_back({Sign::Accept, Text::HintSelect});
    if (row && row->kind == Kind::Bind) hints.push_back({Sign::Clear, Text::HintClear});
    if (s.tabs.size() > 1) hints.push_back({Sign::Pages, Text::HintPages});
    float x = 1216;
    if (m.device() == Device::Mouse) {   /* no keys but buttons */
        for (const auto &h : hints) {
            if (h.first != Sign::Back) continue;
            const std::string t = T(h.second);
            const float w = q.width(q.f.small, t) + 40;
            text_button(q, m, {x - w, 682, w, 30}, t, Press::Back, buttons);
            x -= w + 14;
        }
        hints.clear();
    }
    for (const auto &h : hints) {
        const float end = x;
        const std::string t = T(h.second);
        x -= q.width(q.f.small, t);
        q.text(q.f.small, x, y, HELP, t, 300);
        x -= 7;
        x -= key_sign(q, v, m.device(), h.first, x, y);
        if (h.first == Sign::Back) buttons.push_back({Press::Back, {x, 680, end - x, 34}});
        x -= 22;
    }
    q.text(q.f.small, 64, y, PALE, s.status, x - 80);
}

/* ---- pages */

void row_value(const Painter &q, const View &v, const Menu &m, const Row &r, const Rect &b, bool here) {
    const float y = b.y + b.h / 2 - 1, right = b.x + b.w - 14;
    const ImU32 c = !r.enabled ? DIM : here ? PALE : MUTED;
    switch (r.kind) {
    case Kind::Switch:
        q.text(q.f.row, right - 44, y, c, T(r.on ? Text::On : Text::Off), 90, 1);
        q.lamp(right - 17, y + 1, 10, r.on && r.enabled);
        break;
    case Kind::Choice: {
        const float wide = r.accepts ? 560 : 226;       /* the names of gamepads are long */
        q.arrow(right - wide - 36, y + 1, 16, -1, !r.enabled ? DIM : here ? LAMP : BRASS_HI);
        q.arrow(right - 9, y + 1, 16, 1, !r.enabled ? DIM : here ? LAMP : BRASS_HI);
        q.text(q.f.row, right - 22 - wide / 2, y, c, r.value, wide, .5f);
        break;
    }
    case Kind::Bind:
        for (int i = 0; i < (int)r.slots.size(); i++) {
            const Rect a = Menu::slot_rect(b, i, (int)r.slots.size());
            const bool on = here && m.slot() == i;
            q.box(a.x, a.y, a.w, a.h, on ? BRASS : rgb(0x26300f), 8);
            q.frame(a.x, a.y, a.w, a.h, on ? LAMP : BRASS_LO, 8, on ? 2.5f : 1.5f);
            const std::string &in = r.slots[i];
            if (m.screen().pad_binds && v.pad == Pad::PlayStation && symbol(q, in, a.x + a.w / 2, a.y + a.h / 2, 7, on ? rgb(0xffffff) : PALE)) continue;
            q.text(q.f.small, a.x + a.w / 2, a.y + a.h / 2 - 1, in.empty() ? DIM : on ? rgb(0xffffff) : PALE,
                   in.empty() ? "–" : input_label(in, m.screen().pad_binds, v.pad, v.key_name), a.w - 10, .5f);
        }
        break;
    default:
        if (!r.value.empty()) q.text(q.f.row, right, y, c, r.value, 420, 1);
    }
}

void line_row(const Painter &q, const View &v, const Menu &m, const Hit &h) {
    const Row &r = m.screen().rows[h.index];
    const bool here = m.cursor().zone == Zone::Rows && m.cursor().index == h.index;
    const Rect b = h.r;
    q.capsule(b.x, b.y, b.w, b.h, here ? BRASS : OLIVE_LO, here ? BRASS_HI : OLIVE, here ? BRASS_LO : rgb(0x3a3603));
    q.box(b.x + 40, b.y + 4, b.w - 46, b.h - 11, SLOT, (b.h - 11) / 2);
    q.lamp(b.x + 21, b.y + b.h / 2 - 1, 8, here);
    const float room = r.kind == Kind::Choice ? b.w - (r.accepts ? 690 : 354) : r.kind == Kind::Switch ? 620 : r.kind == Kind::Bind ? 350 : r.value.empty() ? 720 : 280;
    const std::string label = r.label;
    q.text(q.f.row, b.x + 58, b.y + b.h / 2 - 2, !r.enabled || r.kind == Kind::Info ? DIM : here ? PALE : MUTED, label,
           room - (r.restart ? 90 : 0));
    if (r.restart) {
        const float x = b.x + 58 + std::min(q.width(q.f.row, label), room - 90) + 10;
        const std::string mark = T(Text::RestartMark);
        const float w = q.width(q.f.small, mark) + 14;
        q.box(x, b.y + 11, w, b.h - 25, rgb(0x6a3a06), 6);
        q.text(q.f.small, x + 7, b.y + b.h / 2 - 2, rgb(0xffd27a), mark, w);
    }
    row_value(q, v, m, r, b, here);
}

#include "hm_diagram.inc"

void page(const Painter &q, const View &v, const Menu &m) {
    const Screen &s = m.screen();
    const bool tabs = !s.tabs.empty();
    q.plate(372, 124, 844, 486, 22, OLIVE, OLIVE_HI, OLIVE_LO, false);
    for (float x : {384.f, 1204.f})
        for (float y : {132.f, 602.f}) q.screw(x, y);
    nameplate(q, 594, 66, 400, 40, s.title, q.f.title);
    if (tabs) q.plate(48, 146, 300, 58.f * (s.tabs.size() + 1) + 22, 18, OLIVE, OLIVE_HI, OLIVE_LO, false);
    for (const Hit &h : m.hits())
        if (h.zone == Zone::Rows) line_row(q, v, m, h);
    if (s.rows.empty()) q.wrapped(q.f.row, 420, 180, HELP, s.empty, 740, 3);
    const int all = (int)s.rows.size(), seen = m.visible_rows();
    if (all > seen) {
        const float top = 142, len = 50.f * seen - 8, part = len * seen / all;
        q.box(1202, top, 8, len, SLOT, 4);
        q.box(1202, top + (len - part) * m.first_row() / (all - seen), 8, part, BRASS_HI, 4);
    }
    int here = m.cursor().zone == Zone::Rows ? m.cursor().index : -1;
    const bool later = here >= 0 && here < (int)s.rows.size() && s.rows[here].restart;
    std::string help = m.help();
    if (later && !m.asking()) help += std::string(help.empty() ? "" : " ") + T(Text::NextStart) + ".";
    if (s.progress >= 0) {
        q.box(420, 558, 748, 22, SLOT, 11);
        q.box(420, 558, std::max(22.f, 748 * std::min(1.f, s.progress)), 22, LAMP, 11);
    }
    const bool noted = !s.note.empty() && !m.asking();
    q.wrapped(q.f.small, 384, 632, m.asking() || noted ? rgb(0xffd27a) : HELP, noted ? s.note : help, 826, 2);
}

void entries(const Painter &q, const Menu &m) {
    const Screen &s = m.screen();
    if (s.start) q.plate(72, 212, 468, 66.f * std::min((int)s.rows.size(), m.visible_rows()) + 38, 26, OLIVE, OLIVE_HI, OLIVE_LO);
    for (const Hit &h : m.hits()) {
        const bool tab = h.zone == Zone::Tabs;
        if (!tab && !s.start) continue;
        const bool at = m.cursor().zone == h.zone && m.cursor().index == h.index;
        const bool open = tab && h.index == m.open_tab();
        const bool can = tab || s.rows[h.index].enabled;
        const Rect r = h.r;
        q.capsule(r.x, r.y, r.w, r.h, at ? BRASS : rgb(0x6c4606), at ? BRASS_HI : BRASS, BRASS_LO);
        const float in = tab ? 30.f : 46.f;
        q.box(r.x + in, r.y + 6, r.w - in - 8, r.h - 15, SLOT, (r.h - 15) / 2);
        const float cy = r.y + r.h / 2 - 2;
        if (at) q.tri(r.x + 8, cy - 9, r.x + (tab ? 24 : 34), cy + 1, r.x + 8, cy + 11, LAMP);
        else if (open) q.tri(r.x + 10, cy - 6, r.x + 22, cy + 1, r.x + 10, cy + 8, BRASS_HI);
        const std::string label = tab ? h.index == 0 ? T(Text::Back) : s.tabs[h.index - 1].label : s.rows[h.index].label;
        q.text(tab ? q.f.row : q.f.entry, r.x + in + 20, cy, !can ? DIM : at || open ? PALE : MUTED, label, r.w - in - (tab ? 40 : 66));
        if (!tab) q.lamp(r.x + r.w - 28, r.y + r.h / 2 - 1, 9, at);
    }
}

void capture(const Painter &q, const View &v, const Menu &m, std::vector<Button> &buttons) {
    const Capture &c = m.capture();
    q.d->AddRectFilled({0, 0}, {v.w, v.h}, rgb(0x0b0701, 170));
    q.plate(350, 212, 580, 296, 30, OLIVE, OLIVE_HI, OLIVE_LO);
    nameplate(q, 440, 240, 400, 40, c.label, q.f.title);
    q.box(380, 302, 520, 90, SLOT, 20);
    q.text(q.f.entry, 640, 332, PALE, T(c.pad ? Text::PressPad : Text::PressKey), 500, .5f);
    q.text(q.f.small, 640, 370, MUTED, T(c.pad ? Text::PressPadHint : Text::PressKeyHint), 500, .5f);
    q.box(420, 408, 440, 12, SLOT, 6);
    q.box(420, 408, std::max(12.f, 440 * v.capture_left), 12, LAMP, 6);
    text_button(q, m, {440, 442, 190, 40}, T(Text::Cancel), Press::Cancel, buttons);
    text_button(q, m, {650, 442, 190, 40}, T(Text::Empty), Press::Clear, buttons);
}

}

std::string input_label(const std::string &in, bool pad, Pad type, std::string (*key_name)(const std::string &)) {
    if (!pad) {
        const struct { const char *name; Text text; } keys[] = {
            {"Space", Text::KeySpace}, {"Return", Text::KeyEnter}, {"Enter", Text::KeyEnter}, {"Backspace", Text::KeyBackspace},
            {"Left Shift", Text::KeyLShift}, {"Right Shift", Text::KeyRShift}, {"Left Ctrl", Text::KeyLCtrl}, {"Right Ctrl", Text::KeyRCtrl},
            {"Up", Text::KeyUp}, {"Down", Text::KeyDown}, {"Left", Text::KeyLeft}, {"Right", Text::KeyRight},
            {"LMB", Text::MouseLeft}, {"Mouse1", Text::MouseLeft}, {"RMB", Text::MouseRight}, {"Mouse3", Text::MouseRight},
            {"MMB", Text::MouseMiddle}, {"Mouse2", Text::MouseMiddle}};
        for (const auto &k : keys)
            if (in == k.name) return T(k.text);
        if (in == "Mouse4" || in == "Mouse5") return fill(T(Text::MouseSide), in == "Mouse4" ? "1" : "2");
        if (in == "Escape") return "Esc";
        return key_name ? key_name(in) : in;
    }
    const bool ps = type == Pad::PlayStation, nin = type == Pad::Nintendo;
    if (in == "a") return nin ? "B" : ps ? "✕" : "A";
    if (in == "b") return nin ? "A" : ps ? "○" : "B";
    if (in == "x") return nin ? "Y" : ps ? "□" : "X";
    if (in == "y") return nin ? "X" : ps ? "△" : "Y";
    if (in == "leftshoulder") return ps ? "L1" : nin ? "L" : "LB";
    if (in == "rightshoulder") return ps ? "R1" : nin ? "R" : "RB";
    if (in == "lefttrigger" || in == "lefttrigger+") return ps ? "L2" : nin ? "ZL" : "LT";
    if (in == "righttrigger" || in == "righttrigger+") return ps ? "R2" : nin ? "ZR" : "RT";
    if (in == "back") return ps ? "Share" : T(Text::PadView);
    if (in == "start") return ps ? "Options" : T(Text::PadMenu);
    if (in == "dpup") return T(Text::DpadUp);
    if (in == "dpdown") return T(Text::DpadDown);
    if (in == "dpleft") return T(Text::DpadLeft);
    if (in == "dpright") return T(Text::DpadRight);
    if (in == "leftstick") return T(Text::LClick);
    if (in == "rightstick") return T(Text::RClick);
    if (in.size() >= 5 && (in.rfind("left", 0) == 0 || in.rfind("right", 0) == 0)) {
        const bool l = in[0] == 'l';
        const std::string axis = in.substr(l ? 4 : 5);
        const Text way = axis == "x-" ? Text::DirLeft : axis == "x+" ? Text::DirRight : axis == "y-" ? Text::DirUp : axis == "y+" ? Text::DirDown : Text::Count;
        if (way != Text::Count) return fill(T(l ? Text::LStick : Text::RStick), T(way));
    }
    return in;
}

float scale_of(float w, float h) { return std::max(.1f, std::min(w / 1280, h / 720)); }

void to_menu(float w, float h, float px, float py, float *x, float *y) {
    const float s = scale_of(w, h);
    *x = (px - (w - 1280 * s) / 2) / s;
    *y = (py - (h - 720 * s) / 2) / s;
}

Fonts add_fonts(ImFontAtlas *atlas, float scale) {
    static const ImWchar letters[] = {0x20, 0x17F, 0x2013, 0x2026, 0x20AC, 0x20AC, 0x2190, 0x2193, 0};
    static const ImWchar capitals[] = {'A', 'Z', 0};
    const auto add = [&](const unsigned char *data, int size, float px, const ImWchar *range) {
        ImFontConfig c;
        c.FontDataOwnedByAtlas = false;
        c.OversampleH = 2;
        c.PixelSnapH = false;
        return atlas->AddFontFromMemoryTTF((void *)data, size, std::max(8.f, std::round(px * scale)), &c, range);
    };
    const int a = (int)sizeof kTitle, b = (int)sizeof kText;
    Fonts f{};
    f.logo = add(kTitle, a, 84, capitals);
    f.logo_small = add(kTitle, a, 40, capitals);
    f.title = add(kText, b, 34, letters);
    f.entry = add(kText, b, 36, letters);
    f.row = add(kText, b, 28, letters);
    f.small = add(kText, b, 23, letters);
    return f;
}

void draw(ImDrawList *d, const Fonts &fonts, const Menu &m, const View &v) {
    const float s = scale_of(v.w, v.h);
    const Painter q{d, fonts, s, (v.w - 1280 * s) / 2, (v.h - 720 * s) / 2};
    std::vector<Button> buttons;
    background(q, v);
    const Screen &now = m.screen();
    if (now.start) {
        logo(q, 84, 104, true);
        nameplate(q, 196, 162, 220, 28, "RECOMPILED", q.f.small);
        if (!v.in_game) emblem(q, 910, 380, v.time);
        entries(q, m);
        const bool noted = !now.note.empty() && !m.asking();
        const std::string help = noted ? now.note : m.help();
        if (!help.empty()) q.wrapped(q.f.small, 80, 626, m.asking() || noted ? rgb(0xffd27a) : HELP, help, v.in_game || noted ? 1100 : 560, 2);
    } else if (now.diagram) {
        diagram(q, v, m);
    } else {
        logo(q, 56, 80, false);
        page(q, v, m);
        entries(q, m);          /* the tabs, on the plate the page has laid for them */
    }
    if (!v.version.empty()) q.text(q.f.small, 1180, 28, MUTED, v.version, 500, 1, 1.5f);
    foot(q, m, v, buttons);
    if (m.capture().active) {
        buttons.clear();
        capture(q, v, m, buttons);
    }
    m.place_buttons(buttons);
}

std::vector<std::string> take_cut() {
    std::vector<std::string> out;
    out.swap(cut);
    return out;
}

}
