/*
 * Cheats for Frontschweine (SLES-02767). Every one is off until the player
 * switches it on, and only hogs of human teams profit.
 *
 * Time, health and ammunition act inside a battle and are not saved. Promotion
 * points and the next mission belong to the campaign team: they go into the
 * saved game when the player saves.
 */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "cpu_state.h"
#include "mod_plugins.h"

#include "battle.h"

#define PLUGIN_ID "hogsofwar.cheats"
#define PACKAGE_ID "hogsofwar.cheat.cheats"

/* a0 the hog, a1 the damage in 1/128 points. */
#define FN_DAMAGE      0x800A1F08u
#define DAMAGE_WORD    0x27BDFFC0u
/* In the function that spends a shot: the two counters lose one here (v0 the
 * inventory's, v1 the shown one), the hog is in s2. */
#define SITE_AMMO      0x800A4140u
#define AMMO_WORD      0x2442FFFFu
#define SITE_AMMO_SHOWN 0x800A4150u
#define AMMO_SHOWN_WORD 0x2463FFFFu

#define POINTS_FILL 99u
#define GRACE     1000u /* hundredths of a second */

static int s_time, s_health, s_ammo, s_points;
static int s_mission;          /* to be set once, 0: none */
/* The turn length: the game's own, and what was put there instead (0: nothing). */
static uint32_t s_battle, s_own_limit, s_put_limit;
static int s_pushing;

/* -1: not an option of this mod. */
static int set_option(const char* id, const char* value) {
    const int on = strcmp(value, "true") == 0;
    if (strcmp(id, "time") == 0) s_time = on;
    else if (strcmp(id, "health") == 0) s_health = on;
    else if (strcmp(id, "ammo") == 0) s_ammo = on;
    else if (strcmp(id, "points") == 0) s_points = on;
    else return -1;
    return 1;
}

static void read_options(void) {
    static const char* const ids[] = { "time", "health", "ammo", "points" };
    for (int i = 0; i < 4; i++) {
        char value[16];
        if (psx_mod_option_value(PACKAGE_ID, "cheats", ids[i], value, sizeof value))
            (void)set_option(ids[i], value);
    }
    /* The mission is only set when the player changes it, never at a start:
     * the campaign moves on by itself. */
    s_mission = 0;
}

static int option_changed(const char* id, const char* value) {
    if (strcmp(id, "mission") == 0) {
        s_mission = atoi(value); /* "keep" gives 0 */
        return 1;
    }
    return set_option(id, value) > 0;
}

/* The turn ends when the elapsed time reaches the limit: push the limit ahead. */
static void turn_time(void) {
    const uint32_t battle = psx_mod_read_word(BATTLE_POINTER);
    if (!ram_pointer(battle)) return;
    const uint32_t limit = psx_mod_read_word(battle + BATTLE_LIMIT);
    const uint32_t elapsed = psx_mod_read_word(battle + BATTLE_ELAPSED);
    if (battle != s_battle || limit != s_put_limit) {   /* the game has set it */
        s_battle = battle;
        s_own_limit = limit;
        s_put_limit = 0;
    }
    uint32_t wanted;
    if (s_time && human_hog(turn_hog())) {
        wanted = elapsed + s_own_limit;
        s_pushing = 1;
    } else if (!s_put_limit) {
        return;
    } else if (elapsed + GRACE < s_own_limit) {
        wanted = s_own_limit;
    } else if (s_pushing) { /* switched off late in a turn: a little more time */
        wanted = elapsed + GRACE;
        s_pushing = 0;
    } else {
        return;
    }
    psx_mod_write_word(battle + BATTLE_LIMIT, wanted);
    s_put_limit = wanted == s_own_limit ? 0 : wanted;
}

static void hook_battle_frame(CPUState* cpu, uint32_t address) {
    (void)cpu;
    (void)address;
    if (psx_mod_read_word(FN_CAMERA_FRAME) != CAMERA_FRAME_WORD) return;
    turn_time();
}

static void hook_damage(CPUState* cpu, uint32_t address) {
    (void)address;
    if (!s_health || psx_mod_read_word(FN_DAMAGE) != DAMAGE_WORD) return;
    if ((int32_t)cpu->gpr[5] > 0 && human_hog(cpu->gpr[4])) cpu->gpr[5] = 0;
}

static void hook_ammo(CPUState* cpu, uint32_t address) {
    (void)address;
    if (s_ammo && human_hog(cpu->gpr[18])) cpu->gpr[2] += 1u;
}

static void hook_ammo_shown(CPUState* cpu, uint32_t address) {
    (void)address;
    if (s_ammo && human_hog(cpu->gpr[18])) cpu->gpr[3] += 1u;
}

/* The campaign team, between battles: there is no battle manager then. */
static void campaign(void) {
    if (!s_points && !s_mission) return;
    if (ram_pointer(psx_mod_read_word(BATTLE_POINTER))) return;
    const uint32_t pigs = psx_mod_read_byte(TEAMS + TEAM_PIGS);
    if (pigs < 1u || pigs > 8u || psx_mod_read_byte(TEAMS + TEAM_HUMAN) != 1u) return;
    if (s_points && psx_mod_read_half(TEAMS + TEAM_POINTS) < POINTS_FILL)
        psx_mod_write_half(TEAMS + TEAM_POINTS, POINTS_FILL);
    if (s_mission > 0 && s_mission < 26) {
        psx_mod_write_byte(TEAMS + TEAM_MISSION, (uint8_t)s_mission);
        s_mission = 0;
    }
}

PSX_MOD_CONSTRUCTOR(hogsofwar_register_cheats_plugin) {
    (void)psx_mod_register_function_entry_plugin(PLUGIN_ID, FN_CAMERA_FRAME,
                                                 hook_battle_frame);
    (void)psx_mod_register_function_entry_plugin(PLUGIN_ID, FN_DAMAGE,
                                                 hook_damage);
    (void)psx_mod_register_instruction_plugin(PLUGIN_ID, SITE_AMMO, AMMO_WORD,
                                              hook_ammo);
    (void)psx_mod_register_instruction_plugin(PLUGIN_ID, SITE_AMMO_SHOWN,
                                              AMMO_SHOWN_WORD, hook_ammo_shown);
    (void)psx_mod_register_vblank_plugin(PLUGIN_ID, campaign);
    (void)psx_mod_register_activation_plugin(PLUGIN_ID, read_options);
    (void)psx_mod_register_option_changed_plugin(PLUGIN_ID, option_changed);
}
