/*
 * Skips the videos at the start of Frontschweine (SLES-02767): the logos and
 * the long briefing film.
 *
 * The framework can end a video the moment it plays (it presses Start and runs
 * fast). That is switched on for the start only: once no video has been decoded
 * for a while, the boot sequence is over and the cut scenes play as always.
 */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "mod_plugins.h"

#define PLUGIN_ID "hogsofwar.intro-skip"
#define QUIET_VBLANKS 500 /* ten seconds; the boot videos follow each other closely */

extern uint32_t mdec_get_decode_count(void);

static int s_skipping, s_seen, s_quiet;
static uint32_t s_decoded;

static void activate(void) {
    /* Going on from a save state starts in the middle of the game. */
    const char* load = getenv("PSX_LOAD_SLOT");
    s_skipping = !(load && strcmp(load, "auto") == 0);
    s_seen = s_quiet = 0;
    s_decoded = mdec_get_decode_count();
    if (s_skipping) (void)psx_mod_set_auto_skip_fmv(1);
}

static void watch(void) {
    if (!s_skipping) return;
    const uint32_t decoded = mdec_get_decode_count();
    if (decoded != s_decoded) {
        s_decoded = decoded;
        s_seen = 1;
        s_quiet = 0;
    } else if (s_seen && ++s_quiet >= QUIET_VBLANKS) {
        s_skipping = 0;
        (void)psx_mod_set_auto_skip_fmv(0);
    }
}

PSX_MOD_CONSTRUCTOR(hogsofwar_register_intro_skip_plugin) {
    (void)psx_mod_register_activation_plugin(PLUGIN_ID, activate);
    (void)psx_mod_register_vblank_plugin(PLUGIN_ID, watch);
}
