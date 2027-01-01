/* The same menu inside the game: F10, Ctrl+L, or Select together with a press on the left stick.
 *
 * The runtime asks one provider for an in-game menu (psx_menu_host.h). Everything but draw() and detach() runs on the
 * main thread; draw() may run on the one that draws. The lock below keeps the two apart, the pages are only ever
 * asked on the main thread, because they read the mods there.
 */
#include <SDL3/SDL.h>

#include <csignal>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <thread>

#include "cpu_state.h"
#include "gpu.h"
#include "gpu_hd_textures.h"
#include "hm_common.h"
#include "hm_look.h"
#include "hm_mods.h"
#include "hm_netgame.h"
#include "hm_version.h"
#include "host_osd.h"
#include "mod_plugins.h"
#include "psx_menu_host.h"
#include "psx_netplay.h"
#include "savestate.h"

namespace {

using namespace hm;

Look g_look;
bool g_original;              /* what the player wants to see; the picture follows with is_open() */
std::string g_aspect;         /* chosen shape of the picture */
bool g_shadows;               /* soft ones wanted */
Input g_input;

void switch_look(bool original) {
    if (original != g_original) save_original(g_original = original);
}

class GameHost : public Host {
public:
    explicit GameHost(const PsxMenuHost *h) : h_(h) {
        if (h->launcher_game_info) h->launcher_game_info(&info_);
        h->video_get(&video_);
    }

    bool in_game() const override { return true; }
    bool netplay() const override { return h_->netplay_active() != 0; }
    std::string net_status() const override {
        if (!netplay() || !net_active()) return "";
        const auto name = [](int seat) { return seat ? fill(T(Text::Guest), std::to_string(seat)) : std::string(T(Text::HostName)); };
        const int self = psx_netplay_local_slot();
        std::string players, text = fill(T(Text::NetSeat), name(self));
        for (int p = 0; p < 4; p++)
            if (net_owner(p) == self) players += (players.empty() ? "" : ", ") + std::to_string(p + 1);
        if (!players.empty()) text += fill(T(Text::NetPlayers), players);
        return text + fill(T(Text::NetTurn), name(net_turn_seat()));
    }
    bool has_start_menu() const override {
        RecompLauncherCSettings s{};
        if (h_->launcher_settings_get) h_->launcher_settings_get(&s);
        return !std::getenv("PSX_NO_LAUNCHER") && !s.skip_launcher;
    }
    const RecompLauncherCModProvider *mods() const override { return info_.mods; }

    /* What the runtime takes over at once. The rest is set before the start. */
    bool has(Set s) const override { return s == Set::Fullscreen || s == Set::Vsync || s == Set::Volume || s == Set::Smooth; }
    Choice get(Set s) const override {
        const std::string off = T(Text::Off), on = T(Text::On);
        if (s == Set::Fullscreen) {
            Choice c{{off, on}, video_.fullscreen};
            if (c.now == 2) c.names.push_back(T(Text::Exclusive));
            return c;
        }
        if (s == Set::Smooth) return {{off, on}, video_.frame_generation && video_.render_thread};
        if (s == Set::Vsync) {
            Choice c{{off, on, T(Text::Adaptive)}, 0};
            if (info_.has_vsync_vrr) c.names.push_back("VRR");
            for (int i = 0; i < 4; i++)
                if (kVsync[i] == video_.vsync) c.now = i;
            return c;
        }
        return volume_choice(host_volume_get());
    }
    void set(Set s, int i) override {
        if (s == Set::Volume) {
            host_volume_set(i * 5);
            save_volume(i * 5);
            return;
        }
        if (s == Set::Fullscreen) video_.fullscreen = i;
        else if (s == Set::Smooth) video_.frame_generation = video_.render_thread = i;
        else video_.vsync = kVsync[i];
        PsxHostVideoSettings now{};         /* the sharpness may have changed since the menu opened */
        h_->video_get(&now);
        now.fullscreen = video_.fullscreen;
        now.vsync = video_.vsync;
        if (s == Set::Smooth) {
            now.frame_generation = video_.frame_generation;
            now.render_thread = video_.render_thread;
        }
        h_->video_apply(&now);
    }

    bool mod_set(const std::string &p, const std::string &f, const char *o, const std::string &v) override {
        h_->mod_set(p.c_str(), f.c_str(), o, v.c_str());
        return true;                    /* done a moment later; the answer only says whether it needs a restart */
    }
    bool mod_live(const std::string &p, const std::string &f) const override { return psx_mod_option_live_capable(p.c_str(), f.c_str()) != 0; }

    bool can(Live what) const override {
        if (what == Live::Aspect) return !netplay();
        if (what == Live::Precision) return true;
        GpuHdTextureDiag d{};           /* HD textures were on at the start, so there is something to change */
        gpu_hd_textures_get_diag(&d);
        return d.replacements || d.enlarge;
    }
    void set_hd(int times) override {
        gpu_hd_textures_set_shown(times > 0);
        if (times > 0) gpu_hd_textures_set_enlarge(times);
    }
    void set_aspect(const std::string &a) override { show_aspect(g_aspect = a); }
    void set_precision(bool on) override {
        gte_geometry_correction_set(on);
        gpu_texture_correction_set(on);
    }

    bool original() const override { return g_original; }
    void set_original(bool on) override { switch_look(on); }
    bool soft_shadows() const override { return g_shadows; }
    void set_soft_shadows(bool on) override { save_soft_shadows(g_shadows = on); }

    std::string folder() const override { return program_folder(); }
    std::string pad_guid() const override {
        if (!g_input.pad_guid().empty()) return g_input.pad_guid();
        RecompLauncherCSettings s{};
        if (h_->launcher_settings_get) h_->launcher_settings_get(&s);
        return s.player_src[0] == 2 ? s.player_gamepad_guid[0] : "";
    }
    void bindings_changed() override { h_->reload_bindings(); }
    std::vector<PadInfo> pads() const override { return connected_pads(); }
    uint32_t used_pad() const override { return g_input.pad_id(); }

    void language_changed() override { save_language(); }
    bool has_kept() const override { return savestate_auto_ready() != 0; }
    void go(Go g) override { wanted = (int)g; }

    int wanted = -1;

private:
    static constexpr int kVsync[4] = {0, 1, -1, 2};
    const PsxMenuHost *h_;
    RecompLauncherCGameInfo info_{};
    PsxHostVideoSettings video_{};
};

struct Shown {
    explicit Shown(const PsxMenuHost *h) : host(h), pages(host), menu(pages, "start") {}
    GameHost host;
    Pages pages;
    Menu menu;
};

std::mutex g_lock;
const PsxMenuHost *g_host;
SDL_Window *g_window;
std::thread::id g_main;
std::unique_ptr<Shown> g_menu;
Canvas &g_canvas = *new Canvas;   /* only on the drawing thread; never destroyed, OpenGL is gone when the program ends */
Uint64 g_began;
size_t g_pads;                /* a number for the gamepads that are plugged in */
bool g_kept;                  /* what the open menu says about it; the save is only done a moment after it opened */
bool g_pointer;               /* was there before the menu opened */

/* Until all of it is let go, the runtime goes on believing the menu is open, only without the pause and a picture. */
Held g_held;

bool g_going_on;               /* started with "Continue": the state is about to be loaded */
uint32_t g_done_before;       /* states saved and loaded until then */
int g_pictures;               /* since then: the first ones are still empty */

void open_menu(bool save = true) {
    load_language();
    g_kept = savestate_auto_ready() != 0;
    g_menu = std::make_unique<Shown>(g_host);
    g_input.clear();
    g_held.forget();
    g_began = SDL_GetTicks();
    /* the free camera holds the pointer, and cannot let it go itself while the game stands still */
    g_pointer = SDL_CursorVisible();
    SDL_SetWindowRelativeMouseMode(g_window, false);
    SDL_ShowCursor();
    if (save && g_host->auto_save) g_host->auto_save();   /* first: a game that stands still cannot be saved */
    g_host->set_paused(1);              /* a network game goes on */
}

void close_menu() {
    if (!g_menu) return;
    g_menu.reset();
    g_input.clear();
    g_held.wait();
    if (!g_pointer) SDL_HideCursor();
    g_host->set_paused(0);
}

void act() {
    if (!g_menu || g_menu->host.wanted < 0) return;
    const Host::Go go = (Host::Go)g_menu->host.wanted;
    g_menu->host.wanted = -1;
    if (go != Host::Go::Resume && go != Host::Go::MainMenu && go != Host::Go::Quit) return;
    close_menu();
    if (go == Host::Go::MainMenu) {
        /* the runtime can only return to its launcher in builds with network play: the program starts anew */
        go_on_where_left(false);
        g_host->request_exit(PSX_MENU_EXIT_RELAUNCH);
    }
    if (go == Host::Go::Quit) g_host->request_exit(PSX_MENU_EXIT_QUIT);
}

/* The battle is there again, but the player's fingers are not yet on the buttons: it waits in the menu. */
void wait_after_going_on() {
    PSXSavestateStatus s{};
    savestate_get_status(&s);
    if (s.generation == g_done_before || !s.last_load || s.last_slot != SAVESTATE_AUTO_SLOT) return;
    if (++g_pictures < 8) return;
    g_going_on = false;
    const uint32_t STATE = 0x8002AA50, BATTLE = 0x80042768;      /* as game.toml knows a battle */
    if (s.last_ok && psx_mod_read_word(STATE) == BATTLE) open_menu(false);
}

/* The runtime ends at once on SIGTERM, which is how Steam closes a game: go the way of a closed window instead, which
 * saves where the player is. A second SIGTERM ends it at once. */
volatile std::sig_atomic_t g_told_to_end;

void told_to_end(int) {
    g_told_to_end = 1;
    std::signal(SIGTERM, SIG_DFL);
}

int attach(void *, void *window, void *, const PsxMenuHost *host) {
    if (!host || host->abi_version != PSX_MENU_ABI_VERSION) return 0;
    std::lock_guard<std::mutex> l(g_lock);
    g_host = host;
    g_window = (SDL_Window *)window;
    RecompLauncherCSettings saved{};
    if (host->launcher_settings_get) host->launcher_settings_get(&saved);
    if (saved.player_src[0] == 2) prefer_pad(saved.player_gamepad_guid[0]);
    g_main = std::this_thread::get_id();
    static bool first = true;           /* started without the start menu: the volume is not set yet */
    if (const int v = saved_volume(); first && v >= 0) host_volume_set(v);
    first = false;
    std::signal(SIGTERM, told_to_end);
    g_original = saved_original();
    g_shadows = saved_soft_shadows();
    g_aspect.clear();
    const char *load = std::getenv("PSX_LOAD_SLOT");      /* not SDL_getenv: it remembers what was set at the start */
    g_going_on = load && !std::strcmp(load, "auto");
    PSXSavestateStatus s{};
    savestate_get_status(&s);
    g_done_before = s.generation;
    g_pictures = 0;
    return 1;
}

int event(void *, const void *p) {
    if (!p) return 0;
    const SDL_Event &e = *(const SDL_Event *)p;
    std::lock_guard<std::mutex> l(g_lock);
    const bool repeat = g_held.event(e);
    if (!g_host) return 0;
    if (repeat && !g_menu) return 1;
    bool toggle = false, look = false;
    if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) {
        toggle = e.key.key == SDLK_F10 || (e.key.key == SDLK_L && (e.key.mod & SDL_KMOD_CTRL));
        look = e.key.key == SDLK_F3;
    }
    if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN)
        toggle = (e.gbutton.button == SDL_GAMEPAD_BUTTON_BACK || e.gbutton.button == SDL_GAMEPAD_BUTTON_LEFT_STICK) &&
                 g_held.button(e.gbutton.which, SDL_GAMEPAD_BUTTON_BACK) && g_held.button(e.gbutton.which, SDL_GAMEPAD_BUTTON_LEFT_STICK);
    if (look) {
        switch_look(!g_original);
        host_osd_push(T(g_original ? Text::Original : Text::Enhanced), 1500);
        if (g_menu) g_menu->menu.refresh();
        return 1;
    }
    if (toggle) {
        if (g_menu) close_menu();
        else {
            open_menu();
            if (g_menu && e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
                g_input.used(e.gbutton.which);
                g_menu->menu.used(Device::Gamepad);
            }
        }
        return 1;
    }
    if (!g_menu) return 0;
    int w = 0, h = 0;
    SDL_GetWindowSize(g_window, &w, &h);
    g_input.event(e, g_menu->menu, (float)w, (float)h);
    act();
    switch (e.type) {        /* everything the player does stays here; the window's own events go on */
    case SDL_EVENT_KEY_DOWN: case SDL_EVENT_KEY_UP: case SDL_EVENT_TEXT_INPUT: case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_BUTTON_UP: case SDL_EVENT_GAMEPAD_AXIS_MOTION: case SDL_EVENT_MOUSE_MOTION:
    case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP: case SDL_EVENT_MOUSE_WHEEL:
        return 1;
    default:
        return 0;
    }
}

/* The runtime asks this once per picture on the main thread: the place for a held direction, too. */
int is_open(void *) {
    std::lock_guard<std::mutex> l(g_lock);
    if (std::this_thread::get_id() != g_main) return g_menu != nullptr;
    if (g_told_to_end == 1) {
        g_told_to_end = 2;
        SDL_Event quit{};
        quit.type = SDL_EVENT_QUIT;
        SDL_PushEvent(&quit);
    }
    if (g_host) {
        if (g_aspect.empty()) {
            RecompLauncherCGameInfo info{};
            if (g_host->launcher_game_info) g_host->launcher_game_info(&info);
            g_aspect = chosen_aspect(info.mods);
        }
        g_look.tick(g_original, g_shadows, g_host->netplay_active() != 0, g_aspect);
    }
    if (!g_menu && g_host && g_going_on) wait_after_going_on();
    if (!g_menu) return g_host && g_held.waiting();
    if (!g_kept && savestate_auto_ready()) {
        g_kept = true;
        g_menu->menu.refresh();
    }
    test_pads_tick();                   /* the game stands still */
    size_t pads = 0;
    for (const PadInfo &pad : connected_pads()) pads = pads * 31 + pad.id + 1;
    if (pads != g_pads) {
        g_pads = pads;
        g_menu->menu.refresh();
    }
    g_input.tick(g_menu->menu, SDL_GetTicks());
    act();
    return g_menu || g_held.waiting();
}

void set_open(void *, int open) {
    std::lock_guard<std::mutex> l(g_lock);
    if (!g_host) return;
    if (open && !g_menu) open_menu();
    if (!open) {
        close_menu();
        g_held.forget();
    }
}

void draw(void *, int w, int h) {
    std::lock_guard<std::mutex> l(g_lock);
    if (!g_menu) return;
    View v;
    v.w = (float)w;
    v.h = (float)h;
    v.time = (SDL_GetTicks() - g_began) / 1000.0;
    v.in_game = true;
    v.pad = g_input.pad();
    v.capture_left = g_input.capture_left();
    v.version = HM_VERSION_TEXT;
    v.key_name = key_name;
    g_canvas.draw(g_menu->menu, v);
}

void detach(void *) {
    std::lock_guard<std::mutex> l(g_lock);
    g_look.restore();
    g_menu.reset();
    g_held.forget();
    g_canvas.close();
    g_host = nullptr;
}

const PsxMenuProvider kProvider = {PSX_MENU_ABI_VERSION, "frontschweine", nullptr, attach, event, is_open, set_open, draw, detach};

const struct Registered {
    Registered() {
        const char *old = std::getenv("PSX_OLD_MENU");
        if (!(old && *old == '1')) psx_menu_set_provider(&kProvider);
    }
} registered;

}
