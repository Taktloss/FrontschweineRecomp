/* The menu before the game starts.
 *
 * recomp-ui calls its user interface in one place, launcher_backend_run() in launcher_ng_capi.c. CMakeLists.txt
 * renames that one call to hm_menu_run() below, and the picture swap of the old interface to hm_old_present().
 * recomp-ui itself stays as it is, and its own menu still serves what this one does not have.
 */
#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#ifdef _WIN32
#include <winsock2.h>
#else
#include <unistd.h>
#endif

#include "hm_common.h"
#include "hm_mods.h"
#include "host_overlay.h"
#include "hm_netgame.h"
#include "hm_version.h"
#include "launcher_backend.h"
#include "launcher_binds.h"
#include "launcher_debug.h"
#include "launcher_disc_choice.h"
#include "launcher_input.h"
#include "launcher_mod_preparation.h"
#include "launcher_model.h"
#include "launcher_platform.h"
#include "launcher_system_types.h"
#include "mod_plugins.h"
#include "savestate.h"

/* psx_keybinds.h would bring the SDL2 names with it */
extern "C" void psx_keybinds_init(const char *exe_path);

extern "C" void camera_look_net_option(const char *id, const char *value);      /* mods/plugins/camera_look.c */

namespace {
LauncherModel *g_old;  /* the model of the old page that is open, else null */
bool g_back;           /* the player left it for the old start page */
bool g_went_online;
}

/* The old interface has no way out of a page but its start page. Reaching that is "back" here. */
extern "C" void hm_old_present(LauncherPlatform *p) {
    launcher_platform_present(p);
    if (g_old && g_old->view == LNG_VIEW_DASHBOARD && g_old->action == LNG_ACTION_NONE && !p->should_quit &&
        !g_old->setup_wizard_open && !g_old->setup_wizard_suspended_for_bios && !g_old->setup_preparing) {
        g_back = true;
        p->should_quit = true;
    }
}

namespace {

using namespace hm;

/* The old pages have the volume, too, but nobody else writes it down. */
LngAction old_menu(LauncherPlatform *p, LauncherModel *m, const LauncherTheme *th) {
    const int before = m->s.volume;
    const LngAction act = launcher_backend_run(p, m, th);
    if (m->s.volume != before) save_volume(m->s.volume);
    return act;
}

LngAction old_page(LauncherPlatform *p, LauncherModel *m, const LauncherTheme *th, LngView view) {
    launcher_model_set_view(m, view);
    g_old = m;
    g_back = false;
    LngAction act = old_menu(p, m, th);
    g_old = nullptr;
    if (!g_back || act != LNG_ACTION_QUIT) return act;
    p->should_quit = false;
    m->action = LNG_ACTION_NONE;
    return LNG_ACTION_NONE;
}

class StartHost : public Host {
public:
    explicit StartHost(LauncherModel *m) : m_(m) {}

    const RecompLauncherCModProvider *mods() const override { return m_->mods; }
    bool has_kept() const override { return kept_; }

    bool has(Set s) const override {
        if (s == Set::Vsync) return m_->has_vsync;
        if (s == Set::AudioDevice) return m_->num_audio_devices > 0 && m_->audio_device_labels;
        return true;
    }

    Choice get(Set s) const override {
        const std::string off = T(Text::Off), on = T(Text::On);
        if (s == Set::Fullscreen) {     /* the third kind, chosen in the old menu, stays until it is changed */
            Choice c{{off, on}, m_->s.fullscreen};
            if (c.now == 2) c.names.push_back(T(Text::Exclusive));
            return c;
        }
        if (s == Set::Smooth) return {{off, on}, m_->s.frame_generation && m_->s.render_thread};
        if (s == Set::Vsync) {
            Choice c{{off, on, T(Text::Adaptive)}, 0};
            if (m_->has_vsync_vrr) c.names.push_back("VRR");
            for (int i = 0; i < 4; i++)
                if (kVsync[i] == m_->s.vsync) c.now = i;
            return c;
        }
        if (s == Set::Volume) return volume_choice(m_->s.volume);
        Choice c{{T(Text::SystemDefault)}, 0};
        for (int i = 0; i < m_->num_audio_devices; i++) {
            c.names.push_back(m_->audio_device_labels[i] ? m_->audio_device_labels[i] : "?");
            if (m_->audio_device_labels[i] && !std::strcmp(m_->audio_device_labels[i], m_->s.audio_device)) c.now = i + 1;
        }
        if (m_->s.audio_device[0] && !c.now) {
            c.now = (int)c.names.size();
            c.names.push_back(fill(T(Text::NotConnected), m_->s.audio_device));
        }
        return c;
    }

    void set(Set s, int i) override {
        if (s == Set::Fullscreen) launcher_model_set_fullscreen(m_, i);
        else if (s == Set::Vsync) launcher_model_set_vsync(m_, kVsync[i]);
        else if (s == Set::Smooth) m_->s.frame_generation = m_->s.render_thread = i;
        else if (s == Set::Volume) {
            launcher_model_volume_delta(m_, i * 5 - m_->s.volume);
            save_volume(m_->s.volume);
        } else if (i <= m_->num_audio_devices) {
            launcher_model_set_audio_device(m_, i ? m_->audio_device_labels[i - 1] : nullptr);
        }
    }

    /* The menu listens to every gamepad, the game only to that of the player. So a gamepad that is used here is the one
     * of player 1, unless that player's own is there. Gives its name when it is new. */
    std::string claim(SDL_JoystickID id) {
        const auto &s = m_->s;
        const LauncherPad *pad = nullptr;
        for (int i = 0; i < count_; i++) {
            if (s.player_src[0] == 2 && !std::strcmp(s.player_gamepad_guid[0], pads_[i].guid)) return "";
            if ((SDL_JoystickID)pads_[i].id == id) pad = &pads_[i];
        }
        if (!pad) return "";
        for (int q = 1; q < m_->player_count; q++)
            if (s.player_src[q] == 2 && !std::strcmp(s.player_gamepad_guid[q], pad->guid)) return "";
        launcher_model_set_source(m_, 0, 2, pad->id, pad->name, pad->guid);
        launcher_binds_refresh(m_);
        return pad->name;
    }

    /* Started with mouse or keyboard: a gamepad that is there still plays, the keys stay live beside it. */
    void take_pad(SDL_JoystickID used) {
        if (m_->s.player_src[0] != 2 && count_ > 0) claim(used ? used : (SDL_JoystickID)pads_[0].id);
    }

    bool mod_set(const std::string &p, const std::string &f, const char *o, const std::string &v) override {
        const RecompLauncherCModProvider *x = m_->mods;
        const bool ok = !x ? false
            : o ? x->feature_set_option && x->feature_set_option(x->ctx, p.c_str(), f.c_str(), o, v.c_str())
                : x->feature_enable && x->feature_enable(x->ctx, p.c_str(), f.c_str(), v == "true");
        if (ok) psx_mod_save_selection();      /* at once: a program that is killed must not lose it */
        return ok;
    }
    std::string mod_error() const override {
        const char *e = m_->mods && m_->mods->last_error ? m_->mods->last_error(m_->mods->ctx) : nullptr;
        return e && *e ? e : "?";
    }

    bool original() const override { return original_; }
    void set_original(bool on) override { save_original(original_ = on); }
    bool soft_shadows() const override { return saved_soft_shadows(); }
    void set_soft_shadows(bool on) override { save_soft_shadows(on); }
    void language_changed() override { save_language(); }

    std::string folder() const override { return program_folder(); }
    std::string pad_guid() const override {
        if (!input && m_->s.player_src[0] != 2) return "";
        if (input && !input->pad_guid().empty()) return input->pad_guid();
        return m_->s.player_src[0] == 2 ? m_->s.player_gamepad_guid[0] : "";
    }
    /* the old pages keep what the runtime has read, and would write that back */
    void bindings_changed() override { psx_keybinds_init(program_folder().c_str()); }
    std::vector<PadInfo> pads() const override { return connected_pads(); }
    uint32_t used_pad() const override { return input ? input->pad_id() : 0; }

    std::string disc() const override { return m_->rom_present ? m_->rom_full : ""; }
    bool choose_disc(const std::string &path) override {
        const std::string before = disc();
        launcher_model_set_rom(m_, path.c_str());
        if (disc_fits()) return true;
        launcher_model_set_rom(m_, before.c_str());
        return false;
    }
    bool disc_fits() const {
        return m_->rom_present && std::strcmp(m_->rom_size, "--") != 0 &&
               !(m_->profile && m_->profile->verify.mode == 1 && (m_->verify.verdict == 0 || m_->verify.verdict == 3));
    }

    void go(Go g) override { wanted = (int)g; }

    Room *room() override { return &room_; }
    std::string net_version() const override { return HM_VERSION_NUMBER; }
    std::string net_name() const override {
        char name[64] = "";
        return gethostname(name, sizeof name - 1) == 0 ? name : "";
    }
    std::vector<std::string> addresses() const override { return own_addresses(); }
    std::string clipboard() const override {
        char *text = SDL_GetClipboardText();
        const std::string out = text ? text : "";
        SDL_free(text);
        return out;
    }

    void poll_pads() {
        count_ = launcher_input_poll(pads_, LNG_MAX_PADS, m_->has_gyro_controls ? 1 : 0);
        launcher_binds_sync_psx_pad_sources(m_, pads_, count_);
    }
    void keep_pads() { launcher_binds_prepare_psx_launch(m_, pads_, count_); }

    int wanted = -1;
    const Input *input = nullptr;

private:
    Room room_;
    static constexpr int kVsync[4] = {RECOMP_LAUNCHER_VSYNC_OFF, RECOMP_LAUNCHER_VSYNC_ON, RECOMP_LAUNCHER_VSYNC_ADAPTIVE, RECOMP_LAUNCHER_VSYNC_VRR};
    LauncherModel *m_;
    LauncherPad pads_[LNG_MAX_PADS]{};
    int count_ = 0;
    bool original_ = saved_original();
    const bool kept_ = savestate_auto_ready() != 0;       /* read once: this menu is asked for every picture */
};

/* What only the old pages can do at the first start: build the game, take a BIOS. */
bool needs_old_setup(const LauncherModel *m) {
    return m->setup_preparing || (m->setup_wizard_open && m->prepare_required_before_continue);
}

/* The address of the host, typed or pasted on the page that asks for it. */
bool typed(const SDL_Event &e, Menu &menu, Pages &pages) {
    if (e.type != SDL_EVENT_KEY_DOWN || menu.screen().id != "join" || menu.screen().rows.empty() ||
        menu.screen().rows[0].id != "address" || (e.key.mod & (SDL_KMOD_ALT | SDL_KMOD_GUI)))
        return false;
    const SDL_Keycode key = SDL_GetKeyFromScancode(e.key.scancode, e.key.mod, false);
    std::string text;
    if (e.key.mod & SDL_KMOD_CTRL) {
        if (e.key.key != SDLK_V) return false;
        char *clip = SDL_GetClipboardText();
        text = clip ? clip : "";
        SDL_free(clip);
    } else if (e.key.key == SDLK_BACKSPACE) {
        pages.type("");
        menu.refresh();
        return true;
    } else if (e.key.key >= SDLK_KP_1 && e.key.key <= SDLK_KP_0) {
        text = "1234567890"[e.key.key - SDLK_KP_1];
    } else if (e.key.key == SDLK_KP_PERIOD) {
        text = ".";
    } else if (key > 32 && key < 127) {
        text = (char)key;
    } else {
        return false;
    }
    pages.type(text);
    menu.refresh();
    return true;
}

/* After an online game the program starts anew: the start menu says why it ended. */
void start_anew(const LauncherModel *m) {
    const char *why = m->netplay && m->netplay->last_error ? m->netplay->last_error(m->netplay->ctx) : nullptr;
    const std::string w = why ? why : "";
    put_environment("HM_NET_NOTE", w.find("matching") != w.npos || w.find("differently") != w.npos ? "desync"
                                   : w.find("could not") != w.npos ? "link" : w.empty() ? "" : "ended");
#ifndef _WIN32
    std::vector<std::string> args;
    std::ifstream in("/proc/self/cmdline", std::ios::binary);
    for (std::string a; std::getline(in, a, '\0');) args.push_back(a);
    std::vector<char *> argv;
    for (std::string &a : args) argv.push_back(a.data());
    argv.push_back(nullptr);
    /* the runtime's way: its timers would end the new program */
    if (!args.empty()) psx_relaunch_self((int)args.size(), argv.data());
#endif
}

/* Our menu. NONE: the drawing does not work here, the old menu has to do. */
LngAction run(LauncherPlatform *p, LauncherModel *m, const LauncherTheme *th) {
    if (const int v = saved_volume(); v >= 0) launcher_model_volume_delta(m, v - m->s.volume);
    load_language();
    StartHost host(m);
    Pages pages(host);
    Menu menu(pages, "start");
    Input input;
    host.input = &input;
    if (m->s.player_src[0] == 2) prefer_pad(m->s.player_gamepad_guid[0]);
    size_t pads_seen = 0;
    Canvas canvas;
    LauncherModPreparation work;
    bool close = false;
    const Uint64 began = SDL_GetTicks();
    launcher_debug_init();
    if (const char *note = std::getenv("HM_NET_NOTE"); note && *note) {
        const std::string n = note;
        pages.say(T(n == "desync" ? Text::NetDesync : n == "link" ? Text::NetNoLink : Text::NetEnded));
        menu.refresh();
        put_environment("HM_NET_NOTE", "");
    }

    const auto leave_for_old = [&] {
        canvas.close();                        /* the old interface wants the only ImGui context */
    };

    if (m->view != LNG_VIEW_DASHBOARD) {      /* back in the room of a network game */
        const LngAction act = old_page(p, m, th, m->view);
        if (act != LNG_ACTION_NONE) return act;
        menu.refresh();
    }

    while (m->action == LNG_ACTION_NONE || work.job.pending()) {
        using Completion = LauncherModPreparation::Completion;
        switch (work.finish(close || p->should_quit)) {
        case Completion::None: break;
        case Completion::Closed: p->should_quit = true; break;
        case Completion::Prepared: break;
        case Completion::Launch: m->action = LNG_ACTION_LAUNCH; break;
        case Completion::Failed:
            if (!work.job.cancelled()) pages.say(fill(T(Text::StartFailed), work.error()));
            menu.refresh();
            break;
        }
        if (!work.job.pending() && (p->should_quit || m->action != LNG_ACTION_NONE)) break;

        const bool busy = work.job.pending();
        int ww = 0, wh = 0;
        SDL_GetWindowSize(p->window, &ww, &wh);
        SDL_Event e;
        if (SDL_WaitEventTimeout(&e, 16)) do {
            if (e.type == SDL_EVENT_QUIT || e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
                if (busy) close = true;
                else p->should_quit = true;
            } else if (busy) {
                if ((e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_ESCAPE) || (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && e.gbutton.button == SDL_GAMEPAD_BUTTON_EAST))
                    work.job.request_cancel();
            } else if (host.wanted < 0) {
                if (typed(e, menu, pages)) continue;
                input.event(e, menu, (float)ww, (float)wh);
                if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN)
                    if (const std::string name = host.claim(e.gbutton.which); !name.empty()) {
                        pages.say(fill(T(Text::PadIsYours), name));
                        menu.refresh();
                    }
            }
        } while (SDL_PollEvent(&e));
        if (busy && close) work.job.request_cancel();

        launcher_platform_refresh_metrics(p);
        const std::string &at = menu.screen().id;
        if (at != "host" && at != "join" && host.room()->state() != Room::State::Off) host.room()->leave();
        if (host.room()->tick(SDL_GetTicks())) pages.room_changed(menu);
        if (!busy) {
            test_pads_tick();
            host.poll_pads();
            size_t pads_now = 0;
            for (const PadInfo &pad : connected_pads()) pads_now = pads_now * 31 + pad.id + 1;
            if (pads_now != pads_seen) {
                pads_seen = pads_now;
                menu.refresh();
            }
            input.tick(menu, SDL_GetTicks());
        }

        View v;
        v.w = (float)p->pixel_w;
        v.h = (float)p->pixel_h;
        v.time = (SDL_GetTicks() - began) / 1000.0;
        v.pad = input.pad();
        v.capture_left = input.capture_left();
        v.version = HM_VERSION_TEXT;
        v.key_name = key_name;
        glViewport(0, 0, p->pixel_w, p->pixel_h);
        glClearColor(0.08f, 0.05f, 0.02f, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        if (!canvas.draw(menu, v)) {
            std::fprintf(stderr, "menu: cannot draw here, the old menu opens\n");
            leave_for_old();
            return LNG_ACTION_NONE;
        }
        if (busy) {
            if (launcher_debug_step_pending(p)) close = true;
        } else {
            launcher_debug_step(p, m);
        }
        launcher_platform_present(p);

        const int wanted = busy ? -1 : host.wanted;
        host.wanted = -1;
        switch (wanted < 0 ? Host::Go::Resume : (Host::Go)wanted) {
        case Host::Go::Play:
        case Host::Go::Continue:
            go_on_where_left((Host::Go)wanted == Host::Go::Continue);
            if (m->setup_wizard_open && launcher_model_can_finish_setup(m)) launcher_model_finish_setup(m);
            if (m->setup_wizard_open || launcher_model_bios_blocks_play(m) || !launcher_model_can_launch(m) || !launcher_model_prepare_rom_patch(m)) {
                leave_for_old();              /* the old menu knows what is missing, and says it */
                return old_menu(p, m, th);
            }
            host.take_pad(input.pad_id());
            pages.arm_live_features();
            switch (work.launch(m->mods, m->in_session, launcher_model_effective_rom_path(m))) {
            case LauncherModPreparation::Request::Ready: m->action = LNG_ACTION_LAUNCH; break;
            case LauncherModPreparation::Request::Failed: pages.say(fill(T(Text::StartFailed), work.error())); menu.refresh(); break;
            default: break;
            }
            break;
        case Host::Go::OldMenu:
            leave_for_old();
            return old_menu(p, m, th);
        case Host::Go::Online: {
            /* the room's game goes on in the session of the runtime */
            const NetStart start = host.room()->result();
            go_on_where_left(false);
            host.take_pad(input.pad_id());
            if (m->setup_wizard_open || launcher_model_bios_blocks_play(m) || !launcher_model_can_launch(m)) {
                leave_for_old();
                return old_menu(p, m, th);
            }
            RecompLauncherCNetplayLaunch &l = m->s.netplay_launch;
            l = {};
            l.enabled = 1;
            l.local_slot = start.seat;
            l.input_player = -1;
            l.session_id = start.session;
            l.input_delay = start.delay;
            l.input_prediction = 2;
            l.player_count = l.max_slots = start.seats;
            std::snprintf(l.bind_hostport, sizeof l.bind_hostport, "%s", start.bind.c_str());
            std::snprintf(l.peer_hostport, sizeof l.peer_hostport, "%s", start.peer.c_str());
            hand_over(m->mods, "free-look", camera_look_net_option);
            net_begin(start);
            g_went_online = true;
            m->action = LNG_ACTION_LAUNCH;
            break;
        }
        case Host::Go::Quit: m->action = LNG_ACTION_QUIT; break;
        default: break;
        }
        if (work.job.queued()) work.job.start();
    }

    canvas.close();
    if (m->action == LNG_ACTION_NONE) m->action = LNG_ACTION_QUIT;
    if (m->action == LNG_ACTION_LAUNCH || m->action == LNG_ACTION_RELAUNCH) host.keep_pads();
    launcher_input_shutdown();
    return m->action;
}

LngAction menu_run(LauncherPlatform *p, LauncherModel *m, const LauncherTheme *th) {
    if (g_went_online) start_anew(m);      /* the launcher is back: the online game is over */
    const char *old = std::getenv("PSX_OLD_MENU");
    if (!(old && *old == '1') && !m->in_session && !needs_old_setup(m)) {
        const LngAction act = run(p, m, th);
        if (act != LNG_ACTION_NONE) return act;
    }
    return old_menu(p, m, th);
}

}

extern "C" LngAction hm_menu_run(LauncherPlatform *p, LauncherModel *m, const LauncherTheme *th) {
    const std::string before = m->rom_full;
    psx_launcher_disc_chosen("");
    const LngAction act = menu_run(p, m, th);
    /* another disc, and the right one: kept without playing first */
    if (act == LNG_ACTION_QUIT && !m->profile_handoff && before != m->rom_full && launcher_model_can_launch(m))
        psx_launcher_disc_chosen(m->rom_full);
    return act;
}
