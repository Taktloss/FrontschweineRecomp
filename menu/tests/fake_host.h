/* A computer and mods as the menu finds them in this game, for the tests. */
#ifndef HM_FAKE_HOST_H
#define HM_FAKE_HOST_H

#include <cstring>
#include <map>
#include <memory>

#include "../hm_pages.h"
#include "../hm_text.h"

struct FakeFeature { std::string package, id; bool on; std::vector<std::pair<std::string, std::string>> options; };

class FakeHost : public hm::Host {
public:
    FakeHost() {
        provider.ctx = this;
        provider.feature_count = [](void *c) { return (int)((FakeHost *)c)->features.size(); };
        provider.feature_get = [](void *c, int i, RecompLauncherCModFeature *o) {
            const FakeFeature &f = ((FakeHost *)c)->features[i];
            std::strncpy(o->id, f.id.c_str(), sizeof o->id - 1);
            std::strncpy(o->package_id, f.package.c_str(), sizeof o->package_id - 1);
            o->enabled = f.on;
            o->option_count = (int)f.options.size();
            return 1;
        };
        provider.feature_option_get = [](void *c, const char *p, const char *f, int i, RecompLauncherCModOption *o) {
            const FakeFeature *x = ((FakeHost *)c)->find(f);
            if (!x || x->package != p || i >= (int)x->options.size()) return 0;
            std::strncpy(o->id, x->options[i].first.c_str(), sizeof o->id - 1);
            std::strncpy(o->value, x->options[i].second.c_str(), sizeof o->value - 1);
            o->type = x->options[i].second == "true" || x->options[i].second == "false" ? RECOMP_MOD_OPTION_BOOLEAN : RECOMP_MOD_OPTION_CHOICE;
            return 1;
        };
        const auto add = [&](const std::string &p, const std::string &f, bool on, std::vector<std::pair<std::string, std::string>> o) {
            features.push_back({p + f, f, on, std::move(o)});
        };
        const std::string psx = "psx.enhancement.", hog = "hogsofwar.enhancement.";
        add(psx, "internal-resolution", true, {{"resolution", "4x"}});
        add(psx, "image-filtering", false, {{"texture_filtering", "default"}, {"dithering", "default"}});
        add(psx, "post-processing", false, {{"antialiasing", "default"}, {"bloom", "default"}});
        add(psx, "crt-filter", false, {{"screen_model", "default"}, {"scanlines", "default"}});
        add(psx, "hd-textures", false, {{"enlarge", "4x"}});
        add(psx, "pgxp", false, {{"geometry", "true"}, {"perspective", "true"}});
        add(psx, "cpu-overclock", true, {{"percent", "200"}});
        add(psx, "enhanced-audio", false, {});
        add(psx, "cd-audio-smoothing", true, {});
        add(hog, "free-look", true, {{"mouse_speed", "100"}, {"stick_speed", "100"}, {"invert_y", "false"}, {"aim", "true"}, {"walk", "modern"}});
        add(hog, "intro-skip", false, {});
        add(hog, "ntsc-60hz", false, {});
        add(hog, "instant-loading", true, {});
        add(hog, "fast-ai", true, {});
        add("hogsofwar.cheat.", "cheats", true, {{"time", "false"}, {"health", "false"}, {"ammo", "false"}, {"points", "false"}, {"mission", "keep"}});
        features.push_back({"hogsofwar.presentation.widescreen", "widescreen", true, {{"aspect", "16:9"}}});
    }
    FakeFeature *find(const std::string &id) {
        for (auto &f : features)
            if (f.id == id) return &f;
        return nullptr;
    }
    std::string option(const std::string &feature, const std::string &o) {
        for (auto &x : find(feature)->options)
            if (x.first == o) return x.second;
        return "?";
    }

    hm::Room rm;
    hm::Room *room() override { return &rm; }
    std::string net_version() const override { return "1"; }
    std::vector<std::string> addresses() const override { return {"192.168.178.123", "100.101.102.103"}; }
    std::string net_status() const override { return online ? "Online: du bist Gast 1 (Spieler 2, 4) · am Steuer: Gastgeber" : ""; }
    bool in_game() const override { return inside; }
    bool netplay() const override { return online; }
    const RecompLauncherCModProvider *mods() const override { return &provider; }
    bool has(hm::Set s) const override { return !inside || s != hm::Set::AudioDevice; }
    hm::Choice get(hm::Set s) const override {
        using namespace hm;
        const std::string on = T(Text::On), off = T(Text::Off);
        const int at = sets.count(s) ? sets.at(s) : 0;
        switch (s) {
        case Set::Fullscreen: return {{off, on}, at};
        case Set::Vsync: return {{off, on, T(Text::Adaptive)}, at};
        case Set::Volume: return volume_choice(at * 5);
        case Set::Smooth: return {{off, on}, at};
        default: return {{T(Text::SystemDefault), "Starship/Matisse HD Audio Controller Analog Stereo"}, at};
        }
    }
    void set(hm::Set s, int v) override { sets[s] = v; }
    bool mod_set(const std::string &p, const std::string &f, const char *o, const std::string &v) override {
        calls.push_back(f + (o ? std::string("/") + o : "") + "=" + v);
        FakeFeature *x = find(f);
        if (!x || x->package != p) return false;
        if (inside) return true;                 /* done later, as in the game */
        if (!o) x->on = v == "true";
        for (auto &a : x->options)
            if (o && a.first == o) a.second = v;
        return true;
    }
    bool mod_live(const std::string &p, const std::string &f) const override { return f != "cpu-overclock" && !p.empty(); }
    bool can(Live what) const override { return what == Live::Hd ? hd_ready : true; }
    void set_hd(int times) override { hd = times; }
    void set_aspect(const std::string &a) override { aspect = a; }
    void set_precision(bool on) override { precision = on; }
    bool original() const override { return plain; }
    void set_original(bool on) override { plain = on; }
    bool shadows = false;
    bool soft_shadows() const override { return shadows; }
    void set_soft_shadows(bool on) override { shadows = on; }
    std::string folder() const override { return dir; }
    void bindings_changed() override { reloads++; }
    std::vector<hm::PadInfo> pads() const override { return plugged; }
    uint32_t used_pad() const override { return used; }
    std::vector<hm::PadInfo> plugged;
    uint32_t used = 0;
    std::string disc() const override { return disc_path; }
    bool has_kept() const override { return kept; }
    bool choose_disc(const std::string &p) override {
        if (p.find("wrong") != p.npos) return false;
        disc_path = p;
        return true;
    }
    void go(Go g) override { gone.push_back(g); }

    RecompLauncherCModProvider provider{};
    std::vector<FakeFeature> features;
    std::map<hm::Set, int> sets{{hm::Set::Volume, 16}};
    std::vector<std::string> calls;
    std::vector<Go> gone;
    std::string disc_path = "/games/Frontschweine (Germany).cue", dir = "./", aspect;
    bool inside = false, online = false, kept = true, plain = false, hd_ready = false, precision = true;
    int hd = -1, reloads = 0;
};

#endif
