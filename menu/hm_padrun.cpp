/* The part of hm_pads that needs SDL and the game. */
#include <SDL3/SDL.h>

#include <algorithm>
#include <map>

#include "hm_common.h"
#include "hm_netgame.h"
#include "hm_pads.h"
#include "mod_plugins.h"

extern "C" {
void mod_register_frame_hook(void (*hook)(void));
}

namespace {

std::map<SDL_JoystickID, SDL_Gamepad *> g_open;
std::vector<hm::PadInfo> g_places;
std::string g_first;
std::vector<uint32_t> g_route;
hm::PadSettings g_settings;
Uint64 g_read;

/* Once per picture of the game. */
void tick() {
    hm::test_pads_tick();
    const Uint64 now = SDL_GetTicks();
    if (!g_read || now - g_read > 500) {        /* the menu writes them; no need to hurry */
        g_read = now ? now : 1;
        g_settings = hm::load_pad_settings(hm::program_folder() + "menu.ini");
    }
    int humans, turn;
    hm::turn_now(&humans, &turn);
    g_route = hm::route_pads(hm::connected_pads(), g_settings, humans, turn);
    psx_mod_set_port_pads(0, g_route.data(), (int)g_route.size());
}

const struct Registered {
    Registered() { mod_register_frame_hook(tick); }
} registered;

}

namespace hm {

std::vector<PadInfo> connected_pads() {
    std::vector<PadInfo> out;
    int n = 0;
    SDL_JoystickID *ids = SDL_GetGamepads(&n);
    std::map<SDL_JoystickID, SDL_Gamepad *> open;
    for (int i = 0; ids && i < n; i++) {
        const auto had = g_open.find(ids[i]);
        SDL_Gamepad *g = had != g_open.end() ? had->second : SDL_OpenGamepad(ids[i]);
        if (!g) continue;
        if (had != g_open.end()) g_open.erase(had);
        open[ids[i]] = g;
    }
    SDL_free(ids);
    for (const auto &gone : g_open) SDL_CloseGamepad(gone.second);
    g_open.swap(open);
    for (const auto &[id, g] : g_open) {
        char guid[33] = "";
        SDL_GUIDToString(SDL_GetGamepadGUIDForID(id), guid, sizeof guid);
        const char *name = SDL_GetGamepadName(g);
        out.push_back({id, guid, name ? name : "Gamepad"});
    }
    if (g_places.empty()) std::stable_partition(out.begin(), out.end(), [](const PadInfo &p) { return p.guid == g_first; });
    place_pads(g_places, out);
    return g_places;
}

void prefer_pad(const std::string &guid) { g_first = guid; }

}

extern "C" int hm_pad_in_use(uint32_t id) {
    return g_route.empty() || std::find(g_route.begin(), g_route.end(), id) != g_route.end();
}
