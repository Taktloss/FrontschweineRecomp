#include "hm_pages.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <filesystem>

#include "hm_ini.h"
#include "hm_text.h"

namespace fs = std::filesystem;

namespace hm {
namespace {

Row row(const std::string &id, Text label, Kind kind = Kind::Action, const char *help = "") {
    Row r;
    r.id = id;
    r.label = T(label);
    r.kind = kind;
    r.help = help;
    return r;
}

std::string lower(std::string s) {
    for (char &c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

bool ends(const std::string &name, const char *end) {
    const size_t n = std::strlen(end);
    return name.size() > n && lower(name.substr(name.size() - n)) == end;
}

const char *const kAspects[] = {"4:3", "16:9", "21:9"};
/* What an address is typed with on a gamepad; names with other letters come from the clipboard. */
const char *const kLetters = "0123456789.:abcdefghijklmnopqrstuvwxyz-";

std::string seat_name(int seat) { return seat ? fill(T(Text::Guest), std::to_string(seat)) : std::string(T(Text::HostName)); }

}

/* id, row, label, help, mod feature, option, {value of the option, name shown}. The first value is what the game does
 * on its own; an empty name is the value itself. */
struct Pages::Pick {
    const char *id;
    Text label, help;
    const char *feature, *option;
    std::vector<std::pair<const char *, const char *>> values;
    bool translated = false;    /* "-" Off, "+" On, "o" Original, "s" Soft, "f" Fine,
                                 * "m" Modern, "c" Classic */
};

const std::vector<Pages::Pick> &Pages::picks() {
    static const std::vector<Pick> all = {
        {"resolution", Text::Resolution, Text::ResolutionHelp, "internal-resolution", "resolution",
         {{"1x", "1×"}, {"2x", "2×"}, {"3x", "3×"}, {"4x", "4×"}, {"5x", "5×"}, {"6x", "6×"}, {"8x", "8×"}}},
        {"filter", Text::Filter, Text::FilterHelp, "image-filtering", "texture_filtering", {{"nearest", "o"}, {"bilinear", "s"}, {"xbr", "xBR"}}, true},
        {"dither", Text::Dither, Text::DitherHelp, "image-filtering", "dithering", {{"native", "o"}, {"fine", "f"}, {"off", "-"}}, true},
        {"antialias", Text::Antialias, Text::AntialiasHelp, "post-processing", "antialiasing", {{"off", "-"}, {"fxaa", "FXAA"}, {"fxaa_hq", "FXAA HQ"}}, true},
        {"bloom", Text::Bloom, Text::BloomHelp, "post-processing", "bloom", {{"off", "-"}, {"on", "+"}}, true},
        {"crt", Text::Crt, Text::CrtHelp, "crt-filter", "screen_model", {{"raw", "-"}, {"crt", "CRT"}, {"composite", "Composite"}, {"trinitron", "Trinitron"}}, true},
        {"scanlines", Text::Scanlines, Text::ScanlinesHelp, "crt-filter", "scanlines", {{"off", "-"}, {"on", "+"}}, true},
        {"hd", Text::HdTextures, Text::HdHelp, "hd-textures", "enlarge", {{"off", "-"}, {"2x", "2×"}, {"4x", "4×"}}, true},
        {"overclock", Text::Overclock, Text::OverclockHelp, "cpu-overclock", "percent",
         {{"100", "100 %"}, {"150", "150 %"}, {"200", "200 %"}, {"300", "300 %"}, {"400", "400 %"}}},
        {"mouse", Text::MouseSpeed, Text::MouseSpeedHelp, "free-look", "mouse_speed",
         {{"100", "100 %"}, {"125", "125 %"}, {"150", "150 %"}, {"200", "200 %"}, {"250", "250 %"}, {"300", "300 %"}, {"25", "25 %"}, {"50", "50 %"}, {"75", "75 %"}}},
        {"stick", Text::StickSpeed, Text::StickSpeedHelp, "free-look", "stick_speed",
         {{"100", "100 %"}, {"125", "125 %"}, {"150", "150 %"}, {"200", "200 %"}, {"250", "250 %"}, {"300", "300 %"}, {"25", "25 %"}, {"50", "50 %"}, {"75", "75 %"}}},
        {"invert", Text::InvertY, Text::InvertYHelp, "free-look", "invert_y", {{"false", "-"}, {"true", "+"}}, true},
        {"aim", Text::MouseAim, Text::MouseAimHelp, "free-look", "aim", {{"false", "-"}, {"true", "+"}}, true},
        {"walk", Text::Walk, Text::WalkHelp, "free-look", "walk", {{"modern", "m"}, {"classic", "c"}}, true},
        {"cheat_time", Text::CheatTime, Text::CheatTimeHelp, "cheats", "time", {{"false", "-"}, {"true", "+"}}, true},
        {"cheat_health", Text::CheatHealth, Text::CheatHealthHelp, "cheats", "health", {{"false", "-"}, {"true", "+"}}, true},
        {"cheat_ammo", Text::CheatAmmo, Text::CheatAmmoHelp, "cheats", "ammo", {{"false", "-"}, {"true", "+"}}, true},
        {"cheat_points", Text::CheatPoints, Text::CheatPointsHelp, "cheats", "points", {{"false", "-"}, {"true", "+"}}, true},
        {"cheat_mission", Text::CheatMission, Text::CheatMissionHelp, "cheats", "mission",
         {{"keep", "-"}, {"1", "1"}, {"2", "2"}, {"3", "3"}, {"4", "4"}, {"5", "5"}, {"6", "6"}, {"7", "7"}, {"8", "8"}, {"9", "9"},
          {"10", "10"}, {"11", "11"}, {"12", "12"}, {"13", "13"}, {"14", "14"}, {"15", "15"}, {"16", "16"}, {"17", "17"},
          {"18", "18"}, {"19", "19"}, {"20", "20"}, {"21", "21"}, {"22", "22"}, {"23", "23"}, {"24", "24"}, {"25", "25"}}, true},
    };
    return all;
}

/* ---- mods */

void Pages::read_mods() {
    features_.clear();
    const RecompLauncherCModProvider *m = host_.mods();
    if (!m || !m->feature_count || !m->feature_get) return;
    for (int i = 0, n = m->feature_count(m->ctx); i < n; i++) {
        auto f = std::make_unique<Feature>();
        std::memset(&f->f, 0, sizeof f->f);
        if (!m->feature_get(m->ctx, i, &f->f)) continue;
        for (int k = 0; m->feature_option_get && k < f->f.option_count; k++) {
            RecompLauncherCModOption o;
            std::memset(&o, 0, sizeof o);
            if (m->feature_option_get(m->ctx, f->f.package_id, f->f.id, k, &o)) f->options.push_back(o);
        }
        features_.push_back(std::move(f));
    }
}

const Pages::Feature *Pages::find(const std::string &feature) const {
    for (const auto &f : features_)
        if (feature == f->f.id) return f.get();
    return nullptr;
}

static std::string key_of(const RecompLauncherCModFeature &f, const std::string &option = "") {
    return std::string(f.package_id) + "/" + f.id + (option.empty() ? "" : "/" + option);
}

bool Pages::enabled(const Feature &f) const {
    const auto it = posted_.find(key_of(f.f));
    return it != posted_.end() ? it->second == "true" : f.f.enabled != 0;
}

std::string Pages::value(const Feature &f, const std::string &option) const {
    const auto it = posted_.find(key_of(f.f, option));
    if (it != posted_.end()) return it->second;
    for (const auto &o : f.options)
        if (option == o.id) return o.value;
    return "";
}

void Pages::set_mod(const Feature &f, const char *option, const std::string &v) {
    if (!host_.mod_set(f.f.package_id, f.f.id, option, v)) {
        message_ = fill(T(Text::Failed), host_.mod_error());
        return;
    }
    if (host_.in_game()) posted_[key_of(f.f, option ? option : "")] = v;
}

void Pages::arm_live_features() {
    read_mods();
    for (const char *id : {"internal-resolution", "image-filtering", "post-processing", "crt-filter"}) {
        const Feature *f = find(id);
        if (!f || enabled(*f)) continue;
        for (const auto &o : f->options)
            if (o.type == RECOMP_MOD_OPTION_CHOICE && value(*f, o.id) != "default") set_mod(*f, o.id, "default");
        set_mod(*f, nullptr, "true");
    }
}

/* ---- rows of mods */

const Pages::Pick *Pages::pick(const std::string &id) const {
    for (const Pick &p : picks())
        if (id == p.id) return &p;
    return nullptr;
}

/* The place among the values; -1: one the list does not have. */
int Pages::picked(const Pick &p, const Feature &f) const {
    const std::string v = enabled(f) ? value(f, p.option) : p.values[0].first;
    if (v == "default" || v.empty()) return 0;
    for (size_t i = 0; i < p.values.size(); i++)
        if (v == p.values[i].first) return (int)i;
    return -1;
}

void Pages::set_pick(const Pick &p, const Feature &f, int to) {
    const std::string v = p.values[to].first;
    const std::string id = p.feature;
    if (id == "hd-textures") {       /* its switch is what counts, the option says how large */
        if (to == 0) {
            set_mod(f, nullptr, "false");
            host_.set_hd(0);
        } else {
            set_mod(f, "enlarge", v);
            if (!enabled(f)) set_mod(f, nullptr, "true");
            host_.set_hd(std::atoi(v.c_str()));
        }
        return;
    }
    if (id == "cpu-overclock") {
        if (to == 0) set_mod(f, nullptr, "false");
        else {
            set_mod(f, "percent", v);
            if (!enabled(f)) set_mod(f, nullptr, "true");
        }
        return;
    }
    if (!enabled(f)) {
        if (to == 0) return;
        for (const auto &o : f.options)      /* switching it on must change this row only */
            if (o.type == RECOMP_MOD_OPTION_CHOICE && std::strcmp(o.id, p.option) && value(f, o.id) != "default" && id != "free-look" && id != "cheats")
                set_mod(f, o.id, "default");
        set_mod(f, p.option, v);
        set_mod(f, nullptr, "true");
        return;
    }
    set_mod(f, p.option, v);
}

void Pages::add_pick(Screen &s, const char *id) {
    const Pick &p = *pick(id);
    const Feature *f = find(p.feature);
    if (!f) return;
    Row r = row(p.id, p.label, Kind::Choice, T(p.help));
    const int now = picked(p, *f);
    if (now < 0) r.value = value(*f, p.option);
    else {
        const std::string name = p.values[now].second;
        r.value = !p.translated ? name : name == "-" ? T(Text::Off) : name == "+" ? T(Text::On) : name == "o" ? T(Text::Original)
                : name == "s" ? T(Text::Soft) : name == "f" ? T(Text::Fine) : name == "m" ? T(Text::Modern)
                : name == "c" ? T(Text::Classic) : name;
    }
    if (p.values.size() == 2 && std::string(p.values[1].second) == "+") {
        r.kind = Kind::Switch;
        r.on = now == 1;
    }
    r.restart = host_.in_game() && !host_.mod_live(f->f.package_id, f->f.id);
    if (std::string(p.feature) == "hd-textures") r.restart = host_.in_game() && !host_.can(Host::Live::Hd);
    r.enabled = !host_.netplay();
    s.rows.push_back(r);
}

void Pages::add_switch(Screen &s, const char *feature, Text label, Text help) {
    const Feature *f = find(feature);
    if (!f) return;
    Row r = row(std::string("switch:") + feature, label, Kind::Switch, T(help));
    r.on = enabled(*f);
    r.restart = host_.in_game();
    r.enabled = !host_.netplay();
    s.rows.push_back(r);
}

void Pages::add_set(Screen &s, Set set, Text label, Text help) {
    if (!host_.has(set)) return;
    const Choice c = host_.get(set);
    Row r = row("set:" + std::to_string((int)set), label, Kind::Choice, T(help));
    if (c.names.size() == 2 && c.names[0] == T(Text::Off) && c.names[1] == T(Text::On)) {
        r.kind = Kind::Switch;
        r.on = c.now == 1;
    } else if (c.now >= 0 && c.now < (int)c.names.size()) {
        r.value = c.names[c.now];
    }
    s.rows.push_back(r);
}

std::string Pages::aspect_now() const {
    const Feature *f = find("widescreen");
    if (!f || !enabled(*f)) return "4:3";
    return value(*f, "aspect") == "21:9" ? "21:9" : "16:9";
}

/* Without the mod the game's own setting holds, and that has it on. */
bool Pages::precision_now() const {
    const Feature *f = find("pgxp");
    return !f || !enabled(*f) || value(*f, "geometry") == "true" || value(*f, "perspective") == "true";
}

/* ---- pages */

void Pages::picture(Screen &s) {
    Row look = row("look", Text::Look, Kind::Choice, T(Text::LookHelp));
    look.value = T(host_.original() ? Text::Original : Text::Enhanced);
    s.rows.push_back(look);
    add_pick(s, "resolution");
    if (find("widescreen")) {
        Row r = row("aspect", Text::Aspect, Kind::Choice, T(Text::AspectHelp));
        r.value = aspect_now();
        r.enabled = !host_.netplay();
        r.restart = host_.in_game() && !host_.can(Host::Live::Aspect);
        s.rows.push_back(r);
    }
    add_set(s, Set::Fullscreen, Text::Fullscreen, Text::FullscreenHelp);
    add_set(s, Set::Vsync, Text::Vsync, Text::VsyncHelp);
    add_set(s, Set::Smooth, Text::Smooth, Text::SmoothHelp);
    if (!s.rows.empty() && s.rows.back().id == "set:" + std::to_string((int)Set::Smooth)) s.rows.back().restart = true;
    add_pick(s, "hd");
    add_pick(s, "filter");
    Row shadows = row("shadows", Text::SoftShadows, Kind::Switch, T(Text::SoftShadowsHelp));
    shadows.on = host_.soft_shadows();
    s.rows.push_back(shadows);
    if (find("pgxp")) {
        Row r = row("precision", Text::Precision, Kind::Switch, T(Text::PrecisionHelp));
        r.on = precision_now();
        r.restart = host_.in_game() && !host_.can(Host::Live::Precision);
        r.enabled = !host_.netplay();
        s.rows.push_back(r);
    }
    add_pick(s, "antialias");
    add_pick(s, "bloom");
    add_pick(s, "crt");
    add_pick(s, "scanlines");
    add_pick(s, "dither");
    if (!host_.original()) return;
    for (Row &r : s.rows)          /* they stay as they are set, and wait */
        if (r.id != "look" && r.id.rfind("set:", 0) != 0) r.enabled = r.restart = false;
    s.status = T(Text::NotOriginal);
}

void Pages::sound(Screen &s) {
    add_set(s, Set::Volume, Text::Volume, Text::VolumeHelp);
    add_set(s, Set::AudioDevice, Text::AudioDevice, Text::AudioDeviceHelp);
    add_switch(s, "cd-audio-smoothing", Text::CdSmooth, Text::CdSmoothHelp);
    add_switch(s, "enhanced-audio", Text::BetterMix, Text::BetterMixHelp);
}

void Pages::controls(Screen &s) {
    s.rows.push_back(row("preview", Text::PreviewPage, Kind::Action, T(Text::PreviewPageHelp)));
    s.rows.push_back(row("keys", Text::KeysPage, Kind::Action, T(Text::KeysPageHelp)));
    s.rows.push_back(row("pad", Text::PadPage, Kind::Action, T(Text::PadPageHelp)));
    if (!host_.netplay()) s.rows.push_back(row("players", Text::PlayersPage, Kind::Action, T(Text::PlayersPageHelp)));
    add_switch(s, "free-look", Text::FreeLook, Text::FreeLookHelp);
    const Feature *f = find("free-look");
    if (!f || !enabled(*f)) return;
    for (const char *id : {"walk", "aim", "mouse", "stick", "invert"}) add_pick(s, id);
}

/* ---- players and their gamepads */

void Pages::players(Screen &s) {
    s.title = T(Text::PlayersTitle);
    const std::vector<PadInfo> pads = host_.pads();
    const PadSettings set = load_pad_settings(host_.folder() + "menu.ini");
    const std::vector<int> of = assign_pads(pads, set);
    Row turns = row("turns", Text::Turns, Kind::Choice, T(Text::TurnsHelp));
    turns.value = T(set.strict ? Text::TurnsPlayer : Text::TurnsAll);
    s.rows.push_back(turns);
    for (int p = 0; p < kPlayers; p++) {
        Row r = row("player" + std::to_string(p + 1), Text::PlayerRow, Kind::Choice, T(Text::PlayerHelp));
        r.label = fill(T(Text::PlayerRow), std::to_string(p + 1));
        r.accepts = true;
        const std::string &v = set.player[p];
        const bool there = of[p] >= 0 && pads[of[p]].id;
        const std::string named = there ? pad_label(pads, of[p]) : std::string(T(of[p] >= 0 ? Text::PadGone : Text::PadAny));
        if (v.empty() || v == "auto") r.value = fill(T(Text::PadAuto), named);
        else if (v == "any") r.value = T(Text::PadAny);
        else r.value = there ? named : std::string(T(Text::PadGone));
        s.rows.push_back(r);
    }
    const size_t here = pads_present(pads);
    s.status = !here ? std::string(T(Text::PadsNone))
             : here == 1 ? std::string(T(Text::PadsOne))
             : fill(T(Text::PadsMany), std::to_string(here));
}

/* Gives a player a gamepad by its key; who had it before is automatic again. */
static void give(PadSettings &set, int player, const std::string &key) {
    for (int p = 0; p < kPlayers; p++)
        if (key != "auto" && key != "any" && set.player[p] == key) set.player[p] = "auto";
    set.player[player] = key;
}

void Pages::player_change(const std::string &id, int dir) {
    const std::string file = host_.folder() + "menu.ini";
    PadSettings set = load_pad_settings(file);
    if (id == "turns") {
        set.strict = !set.strict;
    } else {
        const int p = id.back() - '1';
        const std::vector<PadInfo> pads = host_.pads();
        std::vector<std::string> all{"auto"};
        for (size_t i = 0; i < pads.size(); i++)
            if (pads[i].id) all.push_back(pad_key(pads, i));
        all.push_back("any");
        const std::string now = set.player[p].empty() ? "auto" : set.player[p];
        const int n = (int)all.size();
        const auto at = std::find(all.begin(), all.end(), now);
        const int next = at == all.end() ? (dir > 0 ? 0 : n - 1) : ((int)(at - all.begin()) + dir + n) % n;
        give(set, p, all[next]);
    }
    save_pad_settings(file, set);
}

void Pages::player_take(const std::string &id) {
    const std::string file = host_.folder() + "menu.ini";
    const std::vector<PadInfo> pads = host_.pads();
    for (size_t i = 0; i < pads.size(); i++)
        if (pads[i].id && pads[i].id == host_.used_pad()) {
            PadSettings set = load_pad_settings(file);
            give(set, id.back() - '1', pad_key(pads, i));
            save_pad_settings(file, set);
        }
}

/* What the game does with each button (as its own page "Steuerung" says, and tried out), on what it is now. */
void Pages::preview(Screen &s) {
    s.title = T(Text::PreviewTitle);
    s.diagram = true;
    const Feature *f = find("free-look");
    const bool look = f && enabled(*f);
    s.tank = armed_ || !look || value(*f, "walk") == "classic";
    const bool aims = armed_ && look && value(*f, "aim") != "false";

    Row view = row("pview", Text::PreviewView, Kind::Choice, T(Text::PreviewViewHelp));
    view.value = T(armed_ ? Text::ViewArmed : Text::ViewFoot);
    s.rows.push_back(view);
    if (look) add_pick(s, "walk");

    const Ini keys = Ini::load(host_.folder() + "keybinds.ini"), pad = Ini::load(host_.folder() + "input.ini");
    const std::string section = pad_section(pad, host_.pad_guid());
    const auto add = [&](std::vector<Use> &to, Text what, int hue, const std::vector<std::string> &inputs) {
        if (!inputs.empty()) to.push_back({T(what), hue, inputs});
    };
    const auto on = [&](bool gamepad, std::initializer_list<const char *> ids) {
        std::vector<std::string> out;
        for (const char *id : ids)
            for (const Action &a : gamepad ? pad_actions() : key_actions()) {
                if (std::strcmp(a.id, id)) continue;
                for (int slot = 0; slot < (gamepad ? 1 : 2); slot++) {
                    const std::string in = gamepad ? pad_bound(pad, section, a) : key_bound(keys, a, slot);
                    if (!in.empty() && in != "none") out.push_back(in);
                }
            }
        return out;
    };
    for (bool gamepad : {false, true}) {
        std::vector<Use> &to = gamepad ? s.pad : s.keys;
        add(to, s.tank ? Text::FnTank : Text::FnWalk, 0,
            gamepad ? on(true, {"up", "down", "left", "right", "ls_up", "ls_down", "ls_left", "ls_right"})
                    : on(false, {"up", "left", "down", "right"}));
        add(to, armed_ ? Text::FnFire : Text::FnAction, 1, on(gamepad, {"cross"}));
        add(to, Text::FnJump, 2, on(gamepad, {"square"}));
        add(to, Text::FnWeapons, 3, on(gamepad, {"circle"}));
        add(to, armed_ ? Text::FnAway : Text::FnEnter, 4, on(gamepad, {"triangle"}));
        add(to, armed_ ? Text::FnScope : Text::FnCamera, 5, on(gamepad, {"l1"}));
        if (armed_) {
            add(to, Text::FnHigher, 6, on(gamepad, {"r1"}));
            add(to, Text::FnLower, 7, on(gamepad, {"r2"}));
        }
        add(to, Text::FnPause, 8, on(gamepad, {"start"}));
        if (look) {
            std::vector<std::string> in = gamepad ? std::vector<std::string>{"rightstick_move"} : on(false, {"rs_up", "rs_down", "rs_left", "rs_right"});
            if (!gamepad) in.insert(in.begin(), "mousemove");
            add(to, aims ? Text::FnAim : Text::FnLook, 9, in);
        }
    }
}

void Pages::cheats(Screen &s) {
    for (const char *id : {"cheat_time", "cheat_health", "cheat_ammo", "cheat_points"}) add_pick(s, id);
    if (host_.in_game()) add_pick(s, "cheat_mission");     /* it applies when changed, so only to a running game */
}

void Pages::game(Screen &s) {
    Row lang = row("language", Text::Language, Kind::Choice, T(Text::LanguageHelp));
    lang.value = language() == Lang::De ? "Deutsch" : "English";
    if (!host_.in_game()) {
        Row disc = row("disc", Text::Disc, Kind::Action, T(Text::DiscHelp));
        disc.value = fs::u8path(host_.disc()).stem().u8string();
        if (disc.value.empty()) disc.value = T(Text::DiscMissing);
        s.rows.push_back(disc);
    }
    s.rows.push_back(lang);
    add_switch(s, "intro-skip", Text::SkipIntro, Text::SkipIntroHelp);
    add_switch(s, "ntsc-60hz", Text::Hz60, Text::Hz60Help);
    add_pick(s, "overclock");
    add_switch(s, "instant-loading", Text::Instant, Text::InstantHelp);
    add_switch(s, "fast-ai", Text::FastAi, Text::FastAiHelp);
    if (!host_.in_game()) s.rows.push_back(row("old-menu", Text::OldMenu, Kind::Action, T(Text::OldMenuHelp)));
}

void Pages::binds(Screen &s, bool pad) {
    s.title = T(pad ? Text::PadTitle : Text::KeysTitle);
    s.pad_binds = pad;
    const Ini ini = Ini::load(host_.folder() + (pad ? "input.ini" : "keybinds.ini"));
    const std::string section = pad ? pad_section(ini, host_.pad_guid()) : "";
    for (const Action &a : pad ? pad_actions() : key_actions()) {
        Row r = row(a.id, a.label, Kind::Bind, T(pad ? Text::PadBindHelp : Text::BindHelp));
        if (pad) r.slots = {pad_bound(ini, section, a)};
        else r.slots = {key_bound(ini, a, 0), key_bound(ini, a, 1)};
        s.rows.push_back(r);
    }
    s.rows.push_back(row("reset", Text::ResetBinds, Kind::Action, T(Text::ResetBindsHelp)));
    s.rows.back().confirm = T(Text::AskReset);
}

void Pages::bind(const std::string &screen, const std::string &id, int slot, const std::string &input, const std::string &guid) {
    const bool pad = screen == "pad";
    const std::string file = host_.folder() + (pad ? "input.ini" : "keybinds.ini");
    Ini ini = Ini::load(file);
    for (const Action &a : pad ? pad_actions() : key_actions()) {
        if (id != a.id) continue;
        if (pad) bind_pad(ini, pad_section(ini, guid.empty() ? host_.pad_guid() : guid), a, input);
        else bind_key(ini, a, slot, input);
        if (ini.save(file)) host_.bindings_changed();
        return;
    }
}

/* A list of folders and fitting files: usable with a gamepad, unlike the window of the system. */
void Pages::files(Screen &s, const std::string &folder) {
    const fs::path at = fs::u8path(folder);
    s.title = T(Text::ChooseDisc);
    s.status = folder;
    s.empty = T(Text::FolderEmpty);
    const auto entry = [](const std::string &id, const std::string &label, Kind kind = Kind::Action) {
        Row r;
        r.id = id;
        r.label = label;
        r.kind = kind;
        return r;
    };
    if (at.has_parent_path() && at != at.root_path()) s.rows.push_back(entry("dir:" + at.parent_path().u8string(), T(Text::FolderUp)));
#ifdef _WIN32
    if (at == at.root_path())
        for (char c = 'A'; c <= 'Z'; c++) {
            const std::string drive = std::string(1, c) + ":\\";
            std::error_code no;
            if (fs::u8path(drive) != at && fs::exists(fs::u8path(drive), no)) s.rows.push_back(entry("dir:" + drive, drive));
        }
#endif
    std::vector<Row> folders, found;
    std::error_code ec;
    fs::directory_iterator it(at, fs::directory_options::skip_permission_denied, ec);
    if (ec) {
        s.rows.push_back(entry("shut", T(Text::FolderShut), Kind::Info));
        return;
    }
    for (; it != fs::directory_iterator(); it.increment(ec)) {
        if (ec) break;
        const std::string name = it->path().filename().u8string(), full = it->path().u8string();
        if (name.empty() || name[0] == '.') continue;
        std::error_code no;
        if (it->is_directory(no)) folders.push_back(entry("dir:" + full, name + "/"));
        else if (ends(name, ".cue") || ends(name, ".chd")) found.push_back(entry("file:" + full, name));
    }
    const auto by_name = [](const Row &a, const Row &b) { return lower(a.label) < lower(b.label); };
    std::sort(folders.begin(), folders.end(), by_name);
    std::sort(found.begin(), found.end(), by_name);
    if (found.empty() && folders.empty()) found.push_back(entry("none", T(Text::FolderEmpty), Kind::Info));
    s.rows.insert(s.rows.end(), found.begin(), found.end());
    s.rows.insert(s.rows.end(), folders.begin(), folders.end());
}

Choice volume_choice(int percent) {
    Choice c;
    for (int i = 0; i <= 20; i++) c.names.push_back(std::to_string(i * 5) + " %");
    c.now = std::min(20, std::max(0, (percent + 2) / 5));
    c.names[c.now] = std::to_string(percent) + " %";
    return c;
}

std::string Pages::address() const { return Ini::load(host_.folder() + "menu.ini").get("", "address"); }

void Pages::set_address(const std::string &a) {
    const std::string file = host_.folder() + "menu.ini";
    Ini ini = Ini::load(file);
    ini.set("", "address", a);
    ini.save(file);
}

void Pages::type(const std::string &text) {
    message_.clear();
    std::string a = address();
    if (text.empty() && !a.empty()) a.pop_back();
    for (char c : text) {
        c = (char)std::tolower((unsigned char)c);
        if (c && std::strchr(kLetters, c) && a.size() < 60) a += c;
    }
    set_address(a);
}

void Pages::connect(Menu &menu) {
    Room *room = host_.room();
    if (!room) return;
    if (!room->join(address(), host_.net_version(), host_.net_name())) message_ = T(Text::NetAddress);
    menu.refresh();
}

void Pages::room_changed(Menu &menu) {
    Room *room = host_.room();
    if (!room) return;
    if (room->state() == Room::State::Go) return host_.go(Host::Go::Online);
    if (room->state() == Room::State::Off) {
        static const Text why[] = {Text::NetClosed, Text::NetPort, Text::NetAddress, Text::NetNoAnswer,
                                   Text::NetVersion, Text::NetFull, Text::NetLost, Text::NetClosed};
        if (room->fail() != Room::Fail::None) message_ = T(why[(int)room->fail()]);
    }
    menu.refresh();
}

/* Who is there and who plays whom. */
void Pages::room_rows(Screen &s) {
    const Room &room = *host_.room();
    for (size_t i = 0; i < room.members().size(); i++) {
        Row r;
        r.id = "member:" + std::to_string(i);
        r.kind = Kind::Info;
        r.label = seat_name((int)i) + ((int)i == room.self() ? std::string(" ") + T(Text::You) : "");
        r.value = room.members()[i];
        s.rows.push_back(r);
    }
    for (int p = 0; p < 4; p++) {
        Row r;
        r.id = "owner:" + std::to_string(p);
        r.kind = room.hosting() ? Kind::Choice : Kind::Info;
        r.label = fill(T(Text::PlayerN), std::to_string(p + 1));
        r.value = seat_name(room.owner(p));
        r.help = T(Text::OwnerHelp);
        s.rows.push_back(r);
    }
}

void Pages::online(Screen &s) {
    Room *room = host_.room();
    if (!room) return;
    const auto info = [&](const char *id, Text label, const std::string &value) {
        Row r = row(id, label, Kind::Info);
        r.value = value;
        s.rows.push_back(r);
    };
    if (s.id == "online") {
        s.title = T(Text::Online);
        s.rows = {row("host", Text::HostGame, Kind::Action, T(Text::HostGameHelp)),
                  row("join", Text::JoinGame, Kind::Action, T(Text::JoinGameHelp))};
        s.status = T(Text::InternetHelp);
    } else if (s.id == "host") {
        s.title = T(Text::HostGame);
        room_rows(s);
        Row start = row("net-start", Text::StartTogether, Kind::Action, T(Text::StartTogetherHelp));
        start.enabled = room->state() == Room::State::Hosting && room->members().size() > 1;
        s.rows.push_back(start);
        std::string list;
        for (const std::string &a : host_.addresses()) list += (list.empty() ? "" : "   ") + a + ":" + std::to_string(room->port());
        s.status = fill(T(Text::YourAddress), list.empty() ? "?" : list);
    } else {
        s.title = T(Text::JoinGame);
        const Room::State at = room->state();
        if (at == Room::State::Off) {
            info("address", Text::Address, address().empty() ? "–" : address());
            Row letter = row("letter", Text::Letter, Kind::Choice, T(Text::LetterHelp));
            letter.value = std::string(1, kLetters[letter_]);
            letter.accepts = true;
            s.rows.push_back(letter);
            s.rows.push_back(row("erase", Text::Erase));
            s.rows.push_back(row("paste", Text::Paste));
            Row go = row("connect", Text::Connect, Kind::Action, T(Text::ConnectHelp));
            go.enabled = !address().empty();
            s.rows.push_back(go);
        } else {
            if (at == Room::State::Joining) info("wait", Text::Address, T(Text::Connecting));
            else room_rows(s);
            s.rows.push_back(row("leave", Text::Disconnect));
            if (at == Room::State::Joined) s.status = T(Text::WaitForHost);
        }
    }
}

Screen Pages::screen(const std::string &id, const std::string &tab) {
    Screen s;
    s.id = id;
    read_mods();
    const bool inside = host_.in_game();
    if (id == "start") {
        s.start = true;
        const bool kept = host_.has_kept() && !host_.netplay();
        if (inside) {
            s.rows = {row("resume", Text::Resume), row("settings", Text::Settings), row("main", Text::MainMenu), row("quit", Text::Quit)};
            s.rows[2].confirm = T(kept ? Text::AskMainMenu : Text::AskMainMenuLost);
            s.rows[2].enabled = !host_.netplay() && host_.has_start_menu();
            s.rows[3].confirm = T(kept ? Text::AskQuit : Text::AskQuitLost);
            if (host_.netplay()) {
                s.rows[2] = row("main", Text::Disconnect);
                s.rows[2].confirm = T(Text::AskDisconnect);
                s.rows[3].confirm = T(Text::AskDisconnect);
            }
            const std::string online = host_.net_status();
            s.status = !host_.netplay() ? T(Text::Paused) : online.empty() ? T(Text::OnlineRunning) : online;
        } else {
            s.rows = {row("continue", Text::Continue, Kind::Action, T(Text::ContinueHelp)), row("play", Text::Play),
                      row("settings", Text::Settings), row("quit", Text::Quit)};
            s.rows[0].enabled = kept && !host_.disc().empty();
            if (host_.room()) {
                s.rows.insert(s.rows.begin() + 2, row("online", Text::Online, Kind::Action, T(Text::OnlineHelp)));
                s.rows[2].enabled = !host_.disc().empty();
            }
            s.status = T(host_.disc().empty() ? Text::DiscMissing : kept ? Text::DiscFound : Text::NoSaveYet);
        }
    } else if (id == "settings") {
        s.tabs = {{"picture", T(Text::TabPicture)}, {"sound", T(Text::TabSound)}, {"controls", T(Text::TabControls)}, {"game", T(Text::TabGame)},
                  {"cheats", T(Text::TabCheats)}};
        const std::string at = tab.empty() ? "picture" : tab;
        if (at == "picture") picture(s);
        else if (at == "sound") sound(s);
        else if (at == "controls") controls(s);
        else if (at == "cheats") cheats(s);
        else game(s);
        for (const Tab &t : s.tabs)
            if (t.id == at) s.title = t.label;
    } else if (id == "keys" || id == "pad") {
        binds(s, id == "pad");
    } else if (id == "preview") {
        preview(s);
    } else if (id == "players") {
        players(s);
    } else if (id == "files") {
        files(s, folder_);
    } else if (id == "online" || id == "host" || id == "join") {
        online(s);
    }
    if (!message_.empty()) s.status = message_;
    return s;
}

void Pages::change(Menu &, const std::string &, const std::string &id, int dir) {
    message_.clear();
    const auto round = [dir](int at, int n) { return (at + dir + n) % n; };
    if (id == "letter") {
        letter_ = round(letter_, (int)std::strlen(kLetters));
    } else if (id.rfind("owner:", 0) == 0) {
        if (Room *room = host_.room()) room->turn_owner(std::atoi(id.c_str() + 6), dir);
    } else if (id == "turns" || (id.rfind("player", 0) == 0 && id != "players")) {
        player_change(id, dir);
    } else if (id == "pview") {
        armed_ = !armed_;
    } else if (id == "look") {
        host_.set_original(!host_.original());
    } else if (id == "language") {
        set_language((Lang)round((int)language(), (int)Lang::Count));
        host_.language_changed();
    } else if (id == "aspect") {
        const Feature *f = find("widescreen");
        if (!f) return;
        const std::string now = aspect_now();
        const std::string next = kAspects[round((int)(std::find(kAspects, kAspects + 3, now) - kAspects), 3)];
        if (next != "4:3") set_mod(*f, "aspect", next);
        if ((next != "4:3") != enabled(*f)) set_mod(*f, nullptr, next != "4:3" ? "true" : "false");
        host_.set_aspect(next);
    } else if (id == "shadows") {
        host_.set_soft_shadows(!host_.soft_shadows());
    } else if (id == "precision") {
        const Feature *f = find("pgxp");
        if (!f) return;
        const bool on = !precision_now();
        set_mod(*f, "geometry", on ? "true" : "false");
        set_mod(*f, "perspective", on ? "true" : "false");
        if (!enabled(*f)) set_mod(*f, nullptr, "true");
        host_.set_precision(on);
    } else if (id.rfind("switch:", 0) == 0) {
        if (const Feature *f = find(id.substr(7))) set_mod(*f, nullptr, enabled(*f) ? "false" : "true");
    } else if (id.rfind("set:", 0) == 0) {
        const Set set = (Set)std::atoi(id.c_str() + 4);
        const Choice c = host_.get(set);
        const int n = (int)c.names.size();
        if (!n) return;
        /* a volume ends at its ends, a list goes round */
        const int next = set == Set::Volume ? std::clamp(c.now + dir, 0, n - 1) : round(c.now, n);
        if (next != c.now) host_.set(set, next);
    } else if (const Pick *p = pick(id)) {
        const Feature *f = find(p->feature);
        if (!f) return;
        const int n = (int)p->values.size(), at = picked(*p, *f);
        const std::string name = p->feature;
        if (name == "free-look" && std::strstr(p->option, "speed")) {      /* a speed ends at its ends */
            std::vector<int> order(n);
            for (int i = 0; i < n; i++) order[i] = i;
            std::sort(order.begin(), order.end(), [&](int a, int b) { return std::atoi(p->values[a].first) < std::atoi(p->values[b].first); });
            const int here = at < 0 ? 0 : (int)(std::find(order.begin(), order.end(), at) - order.begin());
            const int next = order[std::clamp(here + dir, 0, n - 1)];
            if (next != at) set_pick(*p, *f, next);
            return;
        }
        set_pick(*p, *f, at < 0 ? 0 : round(at, n));
    }
}

void Pages::accept(Menu &menu, const std::string &screen, const std::string &id) {
    using Go = Host::Go;
    message_.clear();
    const auto choose = [&] {
        const fs::path now = fs::u8path(host_.disc());
        const char *home = std::getenv("HOME");
        if (!home) home = std::getenv("USERPROFILE");
        std::error_code ec;
        folder_ = !now.empty() && fs::is_directory(now.parent_path(), ec) ? now.parent_path().u8string()
                : home ? std::string(home) : fs::current_path(ec).u8string();
        menu.open("files");
    };
    if (id == "settings" || id == "keys" || id == "pad" || id == "preview" || id == "players" || id == "online" || id == "join") menu.open(id);
    else if (id == "host") {
        Room *room = host_.room();
        if (room && room->host(kNetPort, host_.net_version(), host_.net_name())) menu.open("host");
        else message_ = T(Text::NetPort);
    }
    else if (id == "letter") type(std::string(1, kLetters[letter_]));
    else if (id == "erase") type("");
    else if (id == "paste") {
        set_address("");
        type(host_.clipboard());
    }
    else if (id == "connect") connect(menu);
    else if (id == "leave") {
        if (Room *room = host_.room()) room->leave();
        menu.refresh();
    }
    else if (id == "net-start") {
        if (Room *room = host_.room()) room->start();
    }
    else if (id.rfind("owner:", 0) == 0) change(menu, screen, id, 1);
    else if (screen == "players" && id != "turns") {
        if (menu.device() == Device::Gamepad) player_take(id);
    }
    else if (id == "play") host_.disc().empty() ? choose() : host_.go(Go::Play);
    else if (id == "continue") host_.go(Go::Continue);
    else if (id == "resume") host_.go(Go::Resume);
    else if (id == "main") host_.go(Go::MainMenu);
    else if (id == "quit") host_.go(Go::Quit);
    else if (id == "old-menu") host_.go(Go::OldMenu);
    else if (id == "disc") choose();
    else if (id == "reset") {
        const bool pad = screen == "pad";
        const std::string file = host_.folder() + (pad ? "input.ini" : "keybinds.ini");
        Ini ini = Ini::load(file);
        if (pad) reset_pad(ini, pad_section(ini, host_.pad_guid()));
        else reset_keys(ini);
        if (ini.save(file)) host_.bindings_changed();
    } else if (id.rfind("dir:", 0) == 0) {
        folder_ = id.substr(4);
    } else if (id.rfind("file:", 0) == 0) {
        if (host_.choose_disc(id.substr(5))) menu.back();
        else message_ = T(Text::DiscWrong);
    }
}

void Pages::leave(Menu &) {
    if (host_.in_game()) host_.go(Host::Go::Resume);
}

}
