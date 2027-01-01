/* Every page in both languages and at three sizes, drawn without a window or a graphics card. Fails when one of the
 * menu's own texts does not fit. bilder <folder> writes the pictures (PPM), without a folder it only checks. */
#include <algorithm>
#include <chrono>
#include <thread>
#include <cmath>
#include <cstdio>
#include <string>

#include "imgui.h"
#include "../hm_draw.h"
#include "fake_host.h"

using namespace hm;

struct Paper {
    int w, h;
    std::vector<float> px;
    Paper(int w_, int h_) : w(w_), h(h_), px((size_t)w_ * h_ * 3, 0.f) {}
};

/* triangles with colours, texture and clipping, as a graphics card would */
static void raster(Paper &out, const ImDrawList &d, const unsigned char *tex, int tw, int th) {
    for (const ImDrawCmd &c : d.CmdBuffer) {
        const ImDrawIdx *ix = d.IdxBuffer.Data + c.IdxOffset;
        for (unsigned i = 0; i + 2 < c.ElemCount; i += 3) {
            const ImDrawVert *v[3];
            for (int k = 0; k < 3; k++) v[k] = &d.VtxBuffer[(int)(ix[i + k] + c.VtxOffset)];
            const ImVec2 a = v[0]->pos, b = v[1]->pos, e = v[2]->pos;
            const float area = (b.x - a.x) * (e.y - a.y) - (b.y - a.y) * (e.x - a.x);
            if (std::fabs(area) < 1e-6f) continue;
            const int x0 = std::max({(int)std::floor(std::min({a.x, b.x, e.x})), (int)c.ClipRect.x, 0}), x1 = std::min({(int)std::ceil(std::max({a.x, b.x, e.x})), (int)c.ClipRect.z, out.w});
            const int y0 = std::max({(int)std::floor(std::min({a.y, b.y, e.y})), (int)c.ClipRect.y, 0}), y1 = std::min({(int)std::ceil(std::max({a.y, b.y, e.y})), (int)c.ClipRect.w, out.h});
            const float s = area > 0 ? 1.f : -1.f;
            const auto edge = [&](ImVec2 p, ImVec2 q, float x, float y) { return s * ((q.x - p.x) * (y - p.y) - (q.y - p.y) * (x - p.x)); };
            const auto own = [&](ImVec2 p, ImVec2 q) { const float dx = s * (q.x - p.x), dy = s * (q.y - p.y); return dy < 0 || (dy == 0 && dx > 0); };
            const bool o0 = own(b, e), o1 = own(e, a), o2 = own(a, b);
            for (int y = y0; y < y1; y++)
                for (int x = x0; x < x1; x++) {
                    float w0 = edge(b, e, x + .5f, y + .5f), w1 = edge(e, a, x + .5f, y + .5f), w2 = edge(a, b, x + .5f, y + .5f);
                    if (w0 < 0 || w1 < 0 || w2 < 0 || (w0 == 0 && !o0) || (w1 == 0 && !o1) || (w2 == 0 && !o2)) continue;
                    w0 /= std::fabs(area); w1 /= std::fabs(area); w2 = 1 - w0 - w1;
                    const float u = (v[0]->uv.x * w0 + v[1]->uv.x * w1 + v[2]->uv.x * w2) * tw - .5f, t = (v[0]->uv.y * w0 + v[1]->uv.y * w1 + v[2]->uv.y * w2) * th - .5f;
                    const int iu = (int)std::floor(u), it = (int)std::floor(t);
                    const auto at = [&](int p, int q) { return (float)tex[std::clamp(q, 0, th - 1) * tw + std::clamp(p, 0, tw - 1)]; };
                    const float fu = u - iu, ft = t - it;
                    const auto part = [&](int sh) { return (v[0]->col >> sh & 255) * w0 + (v[1]->col >> sh & 255) * w1 + (v[2]->col >> sh & 255) * w2; };
                    const float cover = ((at(iu, it) * (1 - fu) + at(iu + 1, it) * fu) * (1 - ft) + (at(iu, it + 1) * (1 - fu) + at(iu + 1, it + 1) * fu) * ft) / 255;
                    const float alpha = part(IM_COL32_A_SHIFT) / 255 * cover;
                    float *p = &out.px[((size_t)y * out.w + x) * 3];
                    p[0] += (part(IM_COL32_R_SHIFT) - p[0]) * alpha;
                    p[1] += (part(IM_COL32_G_SHIFT) - p[1]) * alpha;
                    p[2] += (part(IM_COL32_B_SHIFT) - p[2]) * alpha;
                }
        }
    }
}

static void save(const Paper &p, const std::string &file) {
    FILE *f = std::fopen(file.c_str(), "wb");
    if (!f) { std::perror(file.c_str()); std::exit(1); }
    std::fprintf(f, "P6 %d %d 255\n", p.w, p.h);
    std::vector<unsigned char> b(p.px.size());
    for (size_t i = 0; i < b.size(); i++) b[i] = (unsigned char)std::clamp(p.px[i] + .5f, 0.f, 255.f);
    std::fwrite(b.data(), 1, b.size(), f);
    std::fclose(f);
}

int main(int argc, char **argv) {
    const std::string folder = argc > 1 ? argv[1] : "";
    const struct { int w, h; } sizes[] = {{1920, 1080}, {1280, 800}, {2560, 1080}, {854, 480}};
    const struct { const char *name; bool inside; const char *screen, *tab; int down; bool capture, ask, armed; } pages[] = {
        {"start", false, "", "", 0}, {"bild", false, "settings", "picture", 3}, {"bild_unten", false, "settings", "picture", 12},
        {"ton", false, "settings", "sound", 0}, {"steuerung", false, "settings", "controls", 0}, {"spiel", false, "settings", "game", 1},
        {"cheats", false, "settings", "cheats", 2}, {"imspiel_cheats", true, "settings", "cheats", 3},
        {"tasten", false, "keys", "", 4}, {"tasten_druecken", false, "keys", "", 4, true}, {"pad", false, "pad", "", 4},
        {"vorschau", false, "preview", "", 0}, {"vorschau_waffe", false, "preview", "", 0, false, false, true},
        {"imspiel_vorschau", true, "preview", "", 0},
        {"spieler", false, "players", "", 2}, {"imspiel_spieler", true, "players", "", 0},
        {"online", false, "online", "", 0}, {"beitreten", false, "join", "", 1}, {"hosten", false, "host", "", 2},
        {"online_start", false, "", "", 2}, {"disc", false, "files", "", 0}, {"imspiel", true, "", "", 3, false, true}, {"imspiel_bild", true, "settings", "picture", 2}};
    int bad = 0;
    for (const auto &size : sizes) {
        ImGui::CreateContext();
        ImGui::GetIO().IniFilename = nullptr;
        ImGui::GetIO().DisplaySize = {(float)size.w, (float)size.h};
        ImGui::GetIO().BackendFlags |= ImGuiBackendFlags_RendererHasVtxOffset;
        const Fonts fonts = add_fonts(ImGui::GetIO().Fonts, scale_of((float)size.w, (float)size.h));
        unsigned char *tex; int tw, th;
        ImGui::GetIO().Fonts->GetTexDataAsAlpha8(&tex, &tw, &th);
        for (int l = 0; l < (int)Lang::Count; l++)
            for (const auto &p : pages) {
                set_language((Lang)l);
                FakeHost host;
                host.inside = p.inside;
                host.plugged = {{1, "a", "8BitDo Pro 3 Wireless Controller"}, {2, "a", "8BitDo Pro 3 Wireless Controller"},
                                {3, "b", "Sony Interactive Entertainment DualSense Wireless Controller"}};
                Pages source(host);
                Menu menu(source, "start");
                Room guest;
                if (std::string(p.screen) == "host") {      /* with a guest in the room */
                    host.rm.host(47790, "1", "nobara-pc");
                    guest.join("127.0.0.1:47790", "1", "steamdeck");
                    for (int i = 0; i < 200 && host.rm.members().size() < 2; i++) {
                        host.rm.tick(1000 + i * 20);
                        guest.tick(1000 + i * 20);
                        std::this_thread::sleep_for(std::chrono::microseconds(200));
                    }
                }
                if (*p.screen) {
                    menu.open(p.screen, p.tab);
                    if (std::string(p.screen) != "preview") menu.key(Key::Right, Device::Keyboard);   /* there it would switch the view */
                }
                for (int i = 0; i < p.down; i++) menu.key(Key::Down, l % 2 ? Device::Gamepad : Device::Keyboard);
                if (p.ask) menu.key(Key::Accept, Device::Gamepad);
                if (p.armed) menu.key(Key::Right, Device::Keyboard);
                /* the overview of the controls is there for both devices */
                const bool overview = std::string(p.screen) == "preview";
                if (p.capture) menu.start_capture();
                /* the longest explanation counts too */
                const int rows = p.capture || p.ask ? 1 : overview ? 2 : (int)menu.screen().rows.size();
                for (int r = 0; r < std::max(1, rows) * (overview ? 2 : 1); r++) {
                    if (overview) menu.used(r < rows ? Device::Keyboard : Device::Gamepad);
                    ImGui::NewFrame();
                    ImDrawList *d = ImGui::GetForegroundDrawList();
                    View v;
                    v.w = (float)size.w; v.h = (float)size.h; v.time = 1; v.in_game = p.inside;
                    v.pad = (Pad)(l % 2);
                    v.version = "Version 0.1.0.99+ \xC2\xB7 31.12.2026";
                    draw(d, fonts, menu, v);
                    ImGui::Render();
                    for (const std::string &t : take_cut()) {
                        if (std::string(p.name) == "disc") continue;     /* file names are cut as long as they are */
                        std::printf("cut: %s %s %dx%d: %s\n", language_code((Lang)l), p.name, size.w, size.h, t.c_str());
                        bad++;
                    }
                    if ((r == 0 || (overview && r == rows)) && !folder.empty() && l == (int)Lang::De) {
                        Paper out(size.w, size.h);
                        if (p.inside) for (size_t i = 0; i < out.px.size(); i++) out.px[i] = (i / 3 % size.w / 40 + i / 3 / size.w / 40) % 2 ? 200.f : 90.f;
                        raster(out, *d, tex, tw, th);
                        save(out, folder + "/" + p.name + (r ? "_pad_" : "_") + std::to_string(size.w) + ".ppm");
                    }
                    menu.key(Key::Down, overview && r < rows ? Device::Keyboard : Device::Gamepad);
                }
            }
        ImGui::DestroyContext();
    }
    std::printf(bad ? "%d texts do not fit\n" : "bilder ok\n", bad);
    return bad != 0;
}
