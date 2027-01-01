/* The running online game: every participant computes the whole game, only the pads travel (recomp-net, delay sync).
 * The game reads one controller for all, so the pad of the participant whose turn it is goes to it. */
#ifndef HM_NETGAME_H
#define HM_NETGAME_H

#include "hm_room.h"

namespace hm {

/* How many teams of players fight, and which of them (from 0) is at turn, -1: none. */
void turn_now(int *humans, int *turn);

void net_begin(const NetStart &);       /* before the game starts */
bool net_active();                      /* this run started an online game */
int net_owner(int player);              /* game player (from 0) -> seat */
int net_turn_seat();                    /* whose pad counts now */

}
#endif
