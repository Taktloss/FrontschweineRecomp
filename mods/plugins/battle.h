/* Who is at turn in a battle of Frontschweine (SLES-02767). */
#ifndef HOGS_BATTLE_H
#define HOGS_BATTLE_H

#include <stdint.h>

#include "mod_plugins.h"

#define BATTLE_POINTER 0x800F6F08u /* the battle's manager */
#define BATTLE_TURN      0x49Cu    /* the running turn, its hog at +0xC */
#define TURN_HOG         0x0Cu
#define BATTLE_LIMIT     0x42Cu    /* turn length, hundredths of a second */
#define BATTLE_ELAPSED   0x468u
#define HOG_ENTRY        0x36Cu    /* the hog's entry inside its team */
#define TEAMS           0x8002B5B8u
#define TEAM_SIZE            0x26Cu
#define TEAM_PIGS            0x01u
#define TEAM_POINTS          0x16u /* promotion points, a half */
#define TEAM_MISSION         0x19u /* the campaign's next mission */
#define TEAM_HUMAN          0x264u
#define FN_CAMERA_FRAME 0x8005C2D4u
#define CAMERA_FRAME_WORD 0x3C068007u

static inline int ram_pointer(uint32_t p) {
    return (p >> 21) == 0x400u && !(p & 3u);
}

/* The hog whose turn it is, 0 outside a battle. */
static inline uint32_t turn_hog(void) {
    const uint32_t battle = psx_mod_read_word(BATTLE_POINTER);
    if (!ram_pointer(battle)) return 0;
    const uint32_t turn = psx_mod_read_word(battle + BATTLE_TURN);
    if (!ram_pointer(turn)) return 0;
    const uint32_t hog = psx_mod_read_word(turn + TURN_HOG);
    return ram_pointer(hog) ? hog : 0;
}

/* A hog of a team that a player steers, not the computer. */
static inline int human_hog(uint32_t hog) {
    if (!ram_pointer(hog)) return 0;
    const uint32_t entry = psx_mod_read_word(hog + HOG_ENTRY);
    if (entry < TEAMS || entry >= TEAMS + 4u * TEAM_SIZE) return 0;
    const uint32_t team = TEAMS + (entry - TEAMS) / TEAM_SIZE * TEAM_SIZE;
    return psx_mod_read_byte(team + TEAM_HUMAN) == 1u;
}

#endif
