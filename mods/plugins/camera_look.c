/*
 * Free look for Frontschweine (SLES-02767): right stick and mouse swing the
 * battle camera around the hog and tilt it.
 *
 * Each frame 0x8005C2D4 copies the camera target (eye position and angles) into
 * the camera struct, then 0x8005E230 builds the view from it and the drawing
 * passes follow. On entry to the view builder the player's offset turns the
 * angles and carries the eye around the hog by the same amount, so the hog stays
 * where it was on screen. Both are put back before the next copy: following,
 * aiming and the AI never see the offset.
 *
 * Looking around lasts until the player moves or fires; then the camera swings
 * back behind the hog, so a shot always goes where the picture points.
 *
 * While the hog of a player holds a weapon, mouse and right stick aim instead:
 * they turn the hog and raise or lower the weapon directly, within the limits
 * the game's own aiming (0x800A5204) keeps.
 *
 * Modern walking replaces the tank controls while a player's hog is on foot
 * without a weapon. The camera then keeps the direction the player gave it: the
 * camera code is told that the hog faces that way, whatever it really faces.
 * On entry to the game's player control (0x800D1A68) a direction on d-pad or
 * left stick turns the hog that way, relative to the picture, and is handed on
 * as "forward". Walking, jumping and their limits stay the game's own.
 */
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "cpu_state.h"
#include "mod_plugins.h"
#include <SDL3/SDL.h>

#include "battle.h"

extern int hm_pad_in_use(uint32_t id);

#define PLUGIN_ID "hogsofwar.free-look"
#define PACKAGE_ID "hogsofwar.enhancement.free-look"

#define FN_CAMERA_VIEW  0x8005E230u
#define CAM_MODE        0x9Cu     /* in the camera target */
#define CAM_MODE_SCOPE  14u
#define CAM_PITCH      0x340u
#define CAM_YAW        0x344u
#define CAM_EYE        0x334u      /* three words: x, height, z */
#define TARGET_POINTER 0x8007764Cu /* the camera target in use */
#define TARGET_HOG     0x7Cu       /* three halves: x, height, z */
#define ORBIT_LIMIT    4000.0f     /* farther out, the camera is not on the hog */

/* Angles are PS1 units, 4096 to the circle. */
#define STICK_DEADZONE   8000
#define STICK_YAW_RATE   1600.0f /* per second at full deflection */
#define STICK_PITCH_RATE  700.0f
#define MOUSE_YAW           1.4f /* per mouse count */
#define MOUSE_PITCH         0.8f
#define PITCH_UP_LIMIT    180.0f
#define PITCH_DOWN_LIMIT  320.0f
#define RETURN_RATE         9.0f /* share of the offset removed per second */

/* Modern walking. */
#define FN_PLAYER       0x800D1A68u /* a0 the battle's manager */
#define PLAYER_WORD     0x27BDFFB8u
#define FN_HOG_FACING   0x800B341Cu /* a0 hog; writes pitch, yaw, roll */
#define FACING_WORD     0xACA00000u
#define CAMERA_CODE_LO  0x80095000u
#define CAMERA_CODE_HI  0x8009A000u
#define BATTLE_PAD       0x3D4u     /* the game's buttons, active high */
#define BATTLE_PAD_PREV  0x3DCu
#define BATTLE_STICKS    0x3D8u     /* lx, ly, rx, ry as signed bytes */
#define TURN_PORT        0x118u
#define KEY_UP             0x01u
#define KEY_DOWN           0x02u
#define KEY_LEFT           0x04u
#define KEY_RIGHT          0x08u
#define KEY_JUMP           0x40u
#define KEY_LOOK         0x1100u    /* L1: the game's own view, steered by d-pad */
#define TURN_STEP          512      /* per game frame */
#define WALK_WITHIN        512      /* facing this far off, it only turns */
#define ANCHOR_RATE       1500.0f   /* per second, the game camera's own goal */

/* Aiming. Offsets into the hog. */
#define HOG_YAW         0xC8u
#define HOG_PITCH      0x290u  /* half, up is positive */
#define HOG_STATE      0x26Cu  /* 0 on foot */
#define HOG_STATE_AIR     5u   /* jumping or falling */
#define HOG_WEAPON     0x274u
#define HOG_ARMED      0x280u
#define HOG_AIMING     0x304u
#define HOG_BUSY_A     0x314u
#define HOG_BUSY_B     0x318u
#define AIM_YAW           0.8f /* per mouse count */
#define AIM_PITCH         0.7f
#define AIM_STICK_YAW   900.0f /* per second at full deflection */
#define AIM_STICK_PITCH 600.0f
#define AIM_SCOPE         0.3f /* the scope magnifies */
#define PAUSE_MS         250u  /* the turn clock stands still */

/* Pad word bits (active low): d-pad, R2, R1, cross, square. */
#define PAD_ACTIONS 0xCAF0u

extern uint16_t sio_get_pad_buttons_slot(int slot);
extern void sio_get_pad_sticks(int slot, uint8_t out[4]);
extern int psx_host_ui_capture_active(void);

static float s_yaw, s_pitch;
static uint32_t s_camera;
/* Pitch, yaw and eye: what the game had and what was put there instead. */
static const uint32_t CAM_FIELDS[5] = { CAM_PITCH, CAM_YAW, CAM_EYE,
                                        CAM_EYE + 4u, CAM_EYE + 8u };
static uint32_t s_game[5], s_written[5];
static uint64_t s_last_view_ms;
static int s_mouse_free; /* the player let the pointer go with Escape */
static int s_aim = 1;
static float s_aim_yaw, s_aim_pitch; /* what is left below one unit */
static uint32_t s_clock;
static uint64_t s_clock_ms;
static float s_mouse_speed = 1.0f, s_stick_speed = 1.0f, s_invert = 1.0f;
static int s_modern = 1;
static uint32_t s_walker;      /* the hog the camera is held for, 0: none */
static int s_holding;          /* the camera does not follow the hog now */
static float s_view;           /* where the picture points */
static float s_anchor;         /* where the game's camera is told to point */

/* -1: not an option of this mod. */
static int set_option(const char* id, const char* value) {
    if (strcmp(id, "aim") == 0) {
        s_aim = strcmp(value, "true") == 0;
        return 1;
    }
    if (strcmp(id, "walk") == 0) {
        s_modern = strcmp(value, "classic") != 0;
        return 1;
    }
    if (strcmp(id, "invert_y") == 0) {
        s_invert = strcmp(value, "true") == 0 ? -1.0f : 1.0f;
        return 1;
    }
    const int percent = atoi(value);
    if (percent <= 0) return -1;
    if (strcmp(id, "mouse_speed") == 0) s_mouse_speed = percent / 100.0f;
    else if (strcmp(id, "stick_speed") == 0) s_stick_speed = percent / 100.0f;
    else return -1;
    return 1;
}

static void read_options(void) {
    static const char* const ids[] = { "mouse_speed", "stick_speed", "invert_y", "aim",
                                       "walk" };
    for (int i = 0; i < 5; i++) {
        char value[16];
        if (psx_mod_option_value(PACKAGE_ID, "free-look", ids[i], value, sizeof value))
            (void)set_option(ids[i], value);
    }
}

static int option_changed(const char* id, const char* value) {
    return set_option(id, value) > 0;
}

static float stick_value(int raw) {
    if (abs(raw) <= STICK_DEADZONE) return 0.0f;
    const float v = (float)(abs(raw) - STICK_DEADZONE) / (32767 - STICK_DEADZONE);
    const float curved = v > 1.0f ? 1.0f : v * v;
    return raw < 0 ? -curved : curved;
}

/* Strongest right stick of all pads that may steer now. */
static void right_stick(float* x, float* y) {
    int rx = 0, ry = 0, count = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&count);
    for (int i = 0; ids && i < count; i++) {
        SDL_Gamepad* pad = SDL_GetGamepadFromID(ids[i]);
        if (!pad || !hm_pad_in_use((uint32_t)ids[i])) continue;
        const int ax = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTX);
        const int ay = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTY);
        if (abs(ax) > abs(rx)) rx = ax;
        if (abs(ay) > abs(ry)) ry = ay;
    }
    SDL_free(ids);
    /* Keys bound to rs_* and injected test input arrive through the pad port. */
    uint8_t port[4] = { 0x80, 0x80, 0x80, 0x80 };
    sio_get_pad_sticks(0, port);
    const int px = (port[2] - 0x80) * 258, py = (port[3] - 0x80) * 258;
    if (abs(px) > abs(rx)) rx = px;
    if (abs(py) > abs(ry)) ry = py;
    *x = stick_value(rx);
    *y = stick_value(ry);
}

/* Either controller port: two players take turns. */
static int player_acts(void) {
    for (int slot = 0; slot < 2; slot++) {
        uint8_t port[4] = { 0x80, 0x80, 0x80, 0x80 };
        sio_get_pad_sticks(slot, port);
        if (abs(port[0] - 0x80) > 48 || abs(port[1] - 0x80) > 48) return 1;
        if ((uint16_t)~sio_get_pad_buttons_slot(slot) & PAD_ACTIONS) return 1;
    }
    return 0;
}

/* The hog a player is aiming with, 0 if nobody is. */
static uint32_t aiming_hog(void) {
    const uint32_t hog = turn_hog();
    if (!s_aim || !human_hog(hog)) return 0;
    if (psx_mod_read_word(hog + HOG_AIMING) != 1u ||
        psx_mod_read_word(hog + HOG_ARMED) != 1u ||
        !psx_mod_read_word(hog + HOG_WEAPON) ||
        psx_mod_read_word(hog + HOG_STATE) != 0u ||
        (int32_t)psx_mod_read_word(hog + HOG_BUSY_A) > 0 ||
        (int32_t)psx_mod_read_word(hog + HOG_BUSY_B) > 0) return 0;
    return hog;
}

/* The game is paused when its turn clock does not move. */
static int game_paused(uint64_t now) {
    const uint32_t battle = psx_mod_read_word(BATTLE_POINTER);
    if (!ram_pointer(battle)) return 1;
    const uint32_t clock = psx_mod_read_word(battle + BATTLE_ELAPSED);
    if (clock != s_clock) {
        s_clock = clock;
        s_clock_ms = now;
    }
    return now - s_clock_ms > PAUSE_MS;
}

/* The nearest way round, -2048..2048. */
static float wrap(float angle) {
    while (angle > 2048.0f) angle -= 4096.0f;
    while (angle < -2048.0f) angle += 4096.0f;
    return angle;
}

static int holds_weapon(uint32_t hog) {
    return psx_mod_read_word(hog + HOG_ARMED) == 1u &&
           psx_mod_read_word(hog + HOG_WEAPON) != 0u;
}

/* The hog turns to the picture and the camera follows it again. */
static void face_view(uint32_t hog) {
    if (s_walker == hog && psx_mod_read_word(hog + HOG_STATE) == 0u)
        psx_mod_write_word(hog + HOG_YAW, (uint32_t)(int32_t)lroundf(s_view) & 0xFFFu);
    s_walker = 0;
}

/* Whether the camera keeps its direction instead of following the hog. A jump
 * keeps it; a hog that starts in the air (parachute) or sits in something does
 * not get it. */
static int hold_camera(void) {
    const uint32_t hog = turn_hog();
    if (!s_modern || !human_hog(hog)) {
        s_walker = 0;
        return 0;
    }
    const uint32_t state = psx_mod_read_word(hog + HOG_STATE);
    const uint32_t target = psx_mod_read_word(TARGET_POINTER);
    if (holds_weapon(hog) ||
        (ram_pointer(target) && psx_mod_read_word(target + CAM_MODE) == CAM_MODE_SCOPE)) {
        /* Weapon and own view start where the player looks. */
        face_view(hog);
        return 0;
    }
    if (state != 0u && !(state == HOG_STATE_AIR && s_walker == hog)) {
        s_walker = 0;
        return 0;
    }
    if (s_walker != hog) {
        s_walker = hog;
        s_view = s_anchor = (float)psx_mod_read_word(hog + HOG_YAW) + s_yaw;
        s_yaw = 0.0f;
    }
    return 1;
}

/* Turns the hog and its weapon; yaw to the right and pitch upwards count up. */
static void aim(uint32_t hog, float yaw, float pitch) {
    s_aim_yaw += yaw;
    s_aim_pitch += pitch;
    const int turn = (int)s_aim_yaw, lift = (int)s_aim_pitch;
    s_aim_yaw -= (float)turn;
    s_aim_pitch -= (float)lift;
    if (turn)
        psx_mod_write_word(hog + HOG_YAW,
                           (psx_mod_read_word(hog + HOG_YAW) + (uint32_t)turn) & 0xFFFu);
    if (!lift) return;
    const uint32_t weapon = psx_mod_read_word(hog + HOG_WEAPON);
    int low = -0x3FF, high = 0x400;
    if (weapon == 3u || weapon == 5u) low = high = 0;
    else if (weapon == 0x10u || weapon == 0x1Cu || weapon == 0x32u) low = 0x200;
    int value = (int16_t)psx_mod_read_half(hog + HOG_PITCH) + lift;
    value = value < low ? low : value > high ? high : value;
    psx_mod_write_half(hog + HOG_PITCH, (uint16_t)value);
}

static void update_offset(uint32_t camera) {
    const uint64_t now = SDL_GetTicks();
    float dt = (float)(now - s_last_view_ms) / 1000.0f;
    /* After a pause the mouse has moved for the menu, not for the camera. */
    const int resumed = dt > 0.2f;
    s_last_view_ms = now;
    if (dt > 0.1f) dt = 0.1f;

    float sx, sy, mx = 0.0f, my = 0.0f;
    right_stick(&sx, &sy);
    SDL_GetRelativeMouseState(&mx, &my);
    SDL_Window* window = SDL_GetKeyboardFocus();
    if (resumed || !window || !SDL_GetWindowRelativeMouseMode(window)) mx = my = 0.0f;

    const int paused = game_paused(now);
    const int held = !paused && hold_camera();
    const uint32_t hog = paused ? 0 : aiming_hog();
    if (s_holding && !held) s_yaw = 0.0f;
    s_holding = held;
    if (hog) {
        const uint32_t target = psx_mod_read_word(TARGET_POINTER);
        const float scope = ram_pointer(target) &&
            psx_mod_read_word(target + CAM_MODE) == CAM_MODE_SCOPE ? AIM_SCOPE : 1.0f;
        /* The picture has to point where the shot goes. */
        s_yaw = s_pitch = 0.0f;
        aim(hog, scope * (mx * AIM_YAW * s_mouse_speed + sx * AIM_STICK_YAW * s_stick_speed * dt),
            -s_invert * scope * (my * AIM_PITCH * s_mouse_speed + sy * AIM_STICK_PITCH * s_stick_speed * dt));
        return;
    }

    if (held) {
        /* The offset is whatever the game's camera has not reached. */
        s_view = wrap(s_view + sx * STICK_YAW_RATE * s_stick_speed * dt + mx * MOUSE_YAW * s_mouse_speed);
        const float step = ANCHOR_RATE * dt, off = wrap(s_view - s_anchor);
        s_anchor = wrap(s_anchor + (off > step ? step : off < -step ? -step : off));
        s_yaw = wrap(s_view - (float)(int32_t)psx_mod_read_word(camera + CAM_YAW));
        s_pitch += s_invert * (sy * STICK_PITCH_RATE * s_stick_speed * dt + my * MOUSE_PITCH * s_mouse_speed);
    } else if (sx != 0.0f || sy != 0.0f || mx != 0.0f || my != 0.0f) {
        s_yaw += sx * STICK_YAW_RATE * s_stick_speed * dt + mx * MOUSE_YAW * s_mouse_speed;
        s_pitch += s_invert * (sy * STICK_PITCH_RATE * s_stick_speed * dt + my * MOUSE_PITCH * s_mouse_speed);
    } else if (player_acts()) {
        const float keep = 1.0f - RETURN_RATE * dt;
        s_yaw *= keep > 0.0f ? keep : 0.0f;
        s_pitch *= keep > 0.0f ? keep : 0.0f;
    }
    s_yaw = wrap(s_yaw);
    if (s_pitch > PITCH_DOWN_LIMIT) s_pitch = PITCH_DOWN_LIMIT;
    if (s_pitch < -PITCH_UP_LIMIT) s_pitch = -PITCH_UP_LIMIT;
}

/* Moves the eye on a circle around the hog, matching the added angles. */
static void orbit(uint32_t camera, float pitch, float yaw) {
    const uint32_t target = psx_mod_read_word(TARGET_POINTER);
    if ((target >> 24) != 0x80u) return;
    const float hx = (int16_t)psx_mod_read_half(target + TARGET_HOG);
    const float hy = (int16_t)psx_mod_read_half(target + TARGET_HOG + 2u);
    const float hz = (int16_t)psx_mod_read_half(target + TARGET_HOG + 4u);
    const float x = (float)(int32_t)psx_mod_read_word(camera + CAM_EYE) - hx;
    const float y = (float)(int32_t)psx_mod_read_word(camera + CAM_EYE + 4u) - hy;
    const float z = (float)(int32_t)psx_mod_read_word(camera + CAM_EYE + 8u) - hz;
    const float flat = sqrtf(x * x + z * z);
    const float reach = sqrtf(flat * flat + y * y);
    if (reach < 1.0f || reach > ORBIT_LIMIT) return;

    const float turn = yaw * (6.2831853f / 4096.0f);
    const float lift = atan2f(y, flat) + pitch * (6.2831853f / 4096.0f);
    const float scale = flat < 1.0f ? 0.0f : reach * cosf(lift) / flat;
    const float nx = (x * cosf(turn) + z * sinf(turn)) * scale;
    const float nz = (z * cosf(turn) - x * sinf(turn)) * scale;
    psx_mod_write_word(camera + CAM_EYE, (uint32_t)(int32_t)lroundf(hx + nx));
    psx_mod_write_word(camera + CAM_EYE + 4u,
                       (uint32_t)(int32_t)lroundf(hy + reach * sinf(lift)));
    psx_mod_write_word(camera + CAM_EYE + 8u, (uint32_t)(int32_t)lroundf(hz + nz));
}

/* Puts the game's own values back, unless it has written new ones since. */
static void remove_offset(void) {
    if (!s_camera) return;
    int untouched = 1;
    for (int i = 0; i < 5; i++)
        untouched &= psx_mod_read_word(s_camera + CAM_FIELDS[i]) == s_written[i];
    if (untouched)
        for (int i = 0; i < 5; i++)
            psx_mod_write_word(s_camera + CAM_FIELDS[i], s_game[i]);
    s_camera = 0;
}

/* Another module may be loaded at the same addresses. */
static void hook_camera_frame(CPUState* cpu, uint32_t address) {
    (void)cpu;
    (void)address;
    if (psx_mod_read_word(FN_CAMERA_FRAME) != CAMERA_FRAME_WORD) return;
    remove_offset();
}

static void hook_camera_view(CPUState* cpu, uint32_t address) {
    (void)address;
    if (psx_mod_read_word(FN_CAMERA_VIEW) != 0x27BDFFA8u) return;
    remove_offset();
    update_offset(cpu->gpr[4]);
    const int32_t pitch = (int32_t)s_pitch, yaw = (int32_t)s_yaw;
    if (!pitch && !yaw) return;
    s_camera = cpu->gpr[4];
    for (int i = 0; i < 5; i++)
        s_game[i] = psx_mod_read_word(s_camera + CAM_FIELDS[i]);
    orbit(s_camera, (float)pitch, (float)yaw);
    psx_mod_write_word(s_camera + CAM_PITCH, s_game[0] + (uint32_t)pitch);
    psx_mod_write_word(s_camera + CAM_YAW, s_game[1] + (uint32_t)yaw);
    for (int i = 0; i < 5; i++)
        s_written[i] = psx_mod_read_word(s_camera + CAM_FIELDS[i]);
}

/* The camera follows where the player looks, not the hog. */
static int filter_hog_facing(CPUState* cpu, uint32_t address) {
    (void)address;
    const uint32_t from = cpu->gpr[31];
    if (!s_holding || cpu->gpr[4] != s_walker || from < CAMERA_CODE_LO ||
        from >= CAMERA_CODE_HI || psx_mod_read_word(FN_HOG_FACING) != FACING_WORD) return 0;
    psx_mod_write_word(cpu->gpr[5], 0u);
    psx_mod_write_word(cpu->gpr[6], (uint32_t)(int32_t)lroundf(s_anchor) & 0xFFFu);
    psx_mod_write_word(cpu->gpr[7], 0u);
    return 1;
}

/* The direction asked for: x to the right, y away from the camera; returns how
 * far, 0..1. The stick is read from the pad of whoever has the turn: the game's
 * own stick bytes have a dead zone for each axis, which would bend the angle. */
static float wanted_direction(uint32_t battle, uint32_t keys, float* x, float* y) {
    const uint32_t turn = psx_mod_read_word(battle + BATTLE_TURN);
    const uint32_t port = ram_pointer(turn) ? psx_mod_read_word(turn + TURN_PORT) : 2u;
    uint8_t st[4];
    float sx, sy;
    if (port < 2u && psx_mod_read_local_pad_sticks(port, st)) {
        sx = (st[0] - 0x80) / 127.0f;
        sy = -(st[1] - 0x80) / 127.0f;
    } else {
        sx = (int8_t)psx_mod_read_byte(battle + BATTLE_STICKS) / 127.0f;
        sy = -(int8_t)psx_mod_read_byte(battle + BATTLE_STICKS + 1u) / 127.0f;
    }
    const float length = sqrtf(sx * sx + sy * sy);
    const float dx = (float)(!!(keys & KEY_RIGHT) - !!(keys & KEY_LEFT));
    const float dy = (float)(!!(keys & KEY_UP) - !!(keys & KEY_DOWN));
    *x = sx;
    *y = sy;
    if (dx == 0.0f && dy == 0.0f)
        return length < 0.25f ? 0.0f : length > 1.0f ? 1.0f : length;
    /* A stick folded into the d-pad knows the direction more exactly. */
    if (length <= 0.5f || (sx * dx + sy * dy) / (length * sqrtf(dx * dx + dy * dy)) <= 0.9f) {
        *x = dx;
        *y = dy;
    }
    return 1.0f;
}

/* Turns a direction into "the hog faces it and walks forward". */
static void walk(uint32_t battle) {
    const uint32_t hog = turn_hog();
    if (!hold_camera() || psx_mod_read_word(hog + HOG_STATE) != 0u) return;
    const uint32_t keys = psx_mod_read_word(battle + BATTLE_PAD);
    if (keys & KEY_LOOK) {
        face_view(hog);
        s_holding = 0;
        s_yaw = 0.0f;
        return;
    }
    float x, y;
    const float length = wanted_direction(battle, keys, &x, &y);
    uint32_t handed = keys & ~(uint32_t)(KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT);
    int8_t stick = 0;
    if (length > 0.0f) {
        const int target = (int)lroundf(s_view + atan2f(x, y) * (2048.0f / 3.14159265f));
        const int facing = (int)psx_mod_read_word(hog + HOG_YAW);
        int off = (int)wrap((float)((target - facing) & 0xFFF));
        const int jumps = (keys & KEY_JUMP) &&
                          !(psx_mod_read_word(battle + BATTLE_PAD_PREV) & KEY_JUMP);
        const int step = jumps ? off : off > TURN_STEP ? TURN_STEP
                                     : off < -TURN_STEP ? -TURN_STEP : off;
        psx_mod_write_word(hog + HOG_YAW, (uint32_t)(facing + step) & 0xFFFu);
        off -= step;
        if (abs(off) <= WALK_WITHIN) {
            /* A half pushed stick stays with the game's analog walking. */
            if (length < 0.9f) stick = (int8_t)-lroundf(length * 127.0f);
            else handed |= KEY_UP;
        }
    }
    psx_mod_write_word(battle + BATTLE_PAD, handed);
    psx_mod_write_byte(battle + BATTLE_STICKS, 0u);
    psx_mod_write_byte(battle + BATTLE_STICKS + 1u, (uint8_t)stick);
}

static void hook_player(CPUState* cpu, uint32_t address) {
    (void)address;
    if (psx_mod_read_word(FN_PLAYER) != PLAYER_WORD) return;
    walk(cpu->gpr[4]);
}

/* A loaded state is another moment: look behind the hog again. */
static void forget_view(void) {
    s_yaw = s_pitch = 0.0f;
    s_walker = 0;
    s_holding = 0;
    s_camera = 0;
}

/* The pointer belongs to the game while a battle camera is running. */
static void hold_mouse(void) {
    SDL_Window* window = SDL_GetKeyboardFocus();
    const int battle = s_last_view_ms && SDL_GetTicks() - s_last_view_ms < 300;
    if (!battle) {
        s_yaw = s_pitch = 0.0f;
        s_walker = 0;
        s_holding = 0;
        s_mouse_free = 0;
    }
    if (!window) return;
    if (psx_host_ui_capture_active()) {
        if (SDL_GetWindowRelativeMouseMode(window))
            SDL_SetWindowRelativeMouseMode(window, false);
        return;
    }
    const bool* keys = SDL_GetKeyboardState(NULL);
    if (keys[SDL_SCANCODE_ESCAPE]) s_mouse_free = 1;
    else if (SDL_GetMouseState(NULL, NULL)) s_mouse_free = 0;
    const bool hold = battle && !s_mouse_free;
    if (SDL_GetWindowRelativeMouseMode(window) != hold)
        SDL_SetWindowRelativeMouseMode(window, hold);
}

PSX_MOD_CONSTRUCTOR(hogsofwar_register_free_look_plugin) {
    (void)psx_mod_register_function_entry_plugin(PLUGIN_ID, FN_CAMERA_FRAME,
                                                 hook_camera_frame);
    (void)psx_mod_register_function_entry_plugin(PLUGIN_ID, FN_CAMERA_VIEW,
                                                 hook_camera_view);
    (void)psx_mod_register_function_entry_plugin(PLUGIN_ID, FN_PLAYER, hook_player);
    (void)psx_mod_register_function_filter_plugin(PLUGIN_ID, FN_HOG_FACING,
                                                  filter_hog_facing);
    (void)psx_mod_register_vblank_plugin(PLUGIN_ID, hold_mouse);
    (void)psx_mod_register_savestate_plugin(PLUGIN_ID, forget_view);
    (void)psx_mod_register_activation_plugin(PLUGIN_ID, read_options);
    (void)psx_mod_register_option_changed_plugin(PLUGIN_ID, option_changed);
}
