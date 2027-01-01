#include "hm_netgame.h"

#include <cstdio>
#include <cstdlib>

#include "cpu_state.h"
#include "mod_plugins.h"
#include "psx_netplay.h"

extern "C" {
#include "../mods/plugins/battle.h"
}

namespace {

bool g_active;
int g_owner[4];

/* Asked by the runtime once per tick: only guest memory and what all participants hold alike. */
int route(int seats) {
    const int seat = hm::net_turn_seat();
    return seat < seats ? seat : 0;
}

void use(const int (&owner)[4]) {
    for (int i = 0; i < 4; i++) g_owner[i] = owner[i];
    g_active = true;
    psx_netplay_set_pad_router(route);
}

/* A game started from the command line (--net-slot, for tests): HM_NET_OWNERS="0,1,0,1". */
const struct Registered {
    Registered() {
        int o[4] = {0, 1, 0, 1};
        const char *e = std::getenv("HM_NET_OWNERS");
        if (e && std::sscanf(e, "%d,%d,%d,%d", &o[0], &o[1], &o[2], &o[3]) == 4) use(o);
    }
} registered;

}

extern "C" int hm_net_turn_seat(void) { return hm::net_turn_seat(); }

namespace hm {

void turn_now(int *humans, int *turn) {
    *humans = 0;
    *turn = -1;
    if (psx_mod_read_word(0x8002AA50u) != 0x80042768u) return;      /* as game.toml knows a battle */
    const uint32_t hog = turn_hog();
    const uint32_t entry = hog ? psx_mod_read_word(hog + HOG_ENTRY) : 0u;
    const int team = entry >= TEAMS && entry < TEAMS + 4u * TEAM_SIZE ? (int)((entry - TEAMS) / TEAM_SIZE) : -1;
    for (int t = 0; t < 4; t++) {
        const uint32_t at = TEAMS + (uint32_t)t * TEAM_SIZE;
        if (psx_mod_read_byte(at + TEAM_HUMAN) != 1u || !psx_mod_read_byte(at + TEAM_PIGS)) continue;
        if (t == team) *turn = *humans;
        ++*humans;
    }
}

void net_begin(const NetStart &s) { use(s.owner); }
bool net_active() { return g_active; }
int net_owner(int player) { return g_owner[player & 3]; }

/* In a battle the owner of the team at turn; menus, films and the computer's turns belong to the host. */
int net_turn_seat() {
    int humans, turn;
    turn_now(&humans, &turn);
    return turn >= 0 && turn < 4 ? g_owner[turn] : 0;
}

}
