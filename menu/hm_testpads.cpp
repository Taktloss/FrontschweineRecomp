/* Debug builds only: gamepads that exist only inside this program, for tests. The real devices of the computer are
 * not touched.
 *
 * PSX_TEST_PADS=<file>: the file is read once per picture. Each line is
 *   <pad 1..8> <buttons> [lx ly rx ry]      held SDL buttons as a bit mask, sticks -32767..32767
 *   <pad 1..8> off                          the pad is pulled out
 * A pad is plugged in with its first line. Run with SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT=0x1209/0x4850 so that
 * no real pad takes part.
 */
#include "hm_pads.h"

#ifndef PSX_NO_DEBUG_TOOLS
#include <SDL3/SDL.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

SDL_JoystickID g_id[8];
SDL_Joystick *g_pad[8];

void unplug(int i) {
    if (!g_id[i]) return;
    SDL_CloseJoystick(g_pad[i]);
    SDL_DetachVirtualJoystick(g_id[i]);
    g_id[i] = 0;
}

void plug(int i) {
    if (g_id[i]) return;
    static char names[8][16];
    std::snprintf(names[i], sizeof names[i], "Testpad %d", i + 1);
    SDL_VirtualJoystickDesc d;
    SDL_INIT_INTERFACE(&d);
    d.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    d.vendor_id = 0x1209;
    d.product_id = 0x4850;
    d.naxes = SDL_GAMEPAD_AXIS_COUNT;
    d.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    d.button_mask = (1u << SDL_GAMEPAD_BUTTON_COUNT) - 1;
    d.axis_mask = (1u << SDL_GAMEPAD_AXIS_COUNT) - 1;
    d.name = names[i];
    g_id[i] = SDL_AttachVirtualJoystick(&d);
    g_pad[i] = g_id[i] ? SDL_OpenJoystick(g_id[i]) : nullptr;
    if (g_pad[i]) {      /* released triggers rest at the low end */
        SDL_SetJoystickVirtualAxis(g_pad[i], SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_JOYSTICK_AXIS_MIN);
        SDL_SetJoystickVirtualAxis(g_pad[i], SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, SDL_JOYSTICK_AXIS_MIN);
    }
}

}

namespace hm {

void test_pads_tick() {
    static const char *path = std::getenv("PSX_TEST_PADS");
    if (!path) return;
    FILE *f = std::fopen(path, "r");
    if (!f) return;
    char line[128];
    while (std::fgets(line, sizeof line, f)) {
        int n = 0, used = 0;
        if (std::sscanf(line, "%d %n", &n, &used) != 1 || n < 1 || n > 8) continue;
        const int i = n - 1;
        if (!std::strncmp(line + used, "off", 3)) {
            unplug(i);
            continue;
        }
        unsigned buttons = 0;
        int axis[4] = {0, 0, 0, 0};
        if (std::sscanf(line + used, "%i %d %d %d %d", (int *)&buttons, &axis[0], &axis[1], &axis[2], &axis[3]) < 1) continue;
        plug(i);
        if (!g_pad[i]) continue;
        for (int b = 0; b < SDL_GAMEPAD_BUTTON_COUNT; b++) SDL_SetJoystickVirtualButton(g_pad[i], b, (buttons >> b) & 1);
        for (int a = 0; a < 4; a++) SDL_SetJoystickVirtualAxis(g_pad[i], a, (Sint16)axis[a]);
    }
    std::fclose(f);
}

}
#else
namespace hm {
void test_pads_tick() {}
}
#endif
