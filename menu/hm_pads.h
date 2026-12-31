/* Up to four players, one gamepad each. The game reads controller port 1 for everybody and lets the players take
 * turns, so whose gamepad reaches that port follows the turn. */
#ifndef HM_PADS_H
#define HM_PADS_H

#include <cstdint>
#include <string>
#include <vector>

namespace hm {

constexpr int kPlayers = 4;

struct PadInfo {
    uint32_t id = 0;                /* SDL's joystick instance; 0: the place of one that was pulled out */
    std::string guid, name;
};

struct PadSettings {
    bool strict = false;            /* in a battle of two or more players only the one at turn steers */
    std::string player[kPlayers];   /* "": automatic, "any": every gamepad, else the key of one */
};

/* Two pads of a model share their guid: the key counts them in the order given. */
std::string pad_key(const std::vector<PadInfo> &, size_t index);
std::string pad_label(const std::vector<PadInfo> &, size_t index);

PadSettings load_pad_settings(const std::string &ini);
void save_pad_settings(const std::string &ini, const PadSettings &);

/* The pad of each player as an index into pads, -1: every gamepad. Chosen ones first, then the free ones in their
 * order to the automatic players. */
std::vector<int> assign_pads(const std::vector<PadInfo> &, const PadSettings &);

/* What port 1 reads. humans: teams of players in the battle, turn: which of them (from 0) is at turn, -1: none.
 * Empty: leave the port as the launcher set it up, which is so with fewer than two gamepads. */
std::vector<uint32_t> route_pads(const std::vector<PadInfo> &, const PadSettings &, int humans, int turn);

/* ---- the running program (hm_padrun.cpp) */
std::vector<PadInfo> connected_pads();             /* opens them; in the order they were plugged in */
/* A pad keeps its place: one that was pulled out leaves it empty, and the next of its model takes it again. */
void place_pads(std::vector<PadInfo> &places, const std::vector<PadInfo> &now);
void prefer_pad(const std::string &guid);          /* this one comes first: the pad of the launcher */
size_t pads_present(const std::vector<PadInfo> &);
void test_pads_tick();                             /* debug builds: gamepads for tests (hm_testpads.cpp) */

}

/* 0: the pad must not steer now. For the free camera. */
extern "C" int hm_pad_in_use(uint32_t id);

#endif
