/* Keys, sticks and the mouse, as SDL reports them. Needs SDL3, but no window. */
#include "../hm_common.h"
#include "check.h"
#include "fake_host.h"

using namespace hm;

static SDL_Event axis(SDL_JoystickID who, int a, int v) {
    SDL_Event e{};
    e.type = SDL_EVENT_GAMEPAD_AXIS_MOTION;
    e.gaxis.which = who; e.gaxis.axis = (Uint8)a; e.gaxis.value = (Sint16)v;
    return e;
}
static SDL_Event button(SDL_JoystickID who, int b, bool down) {
    SDL_Event e{};
    e.type = down ? SDL_EVENT_GAMEPAD_BUTTON_DOWN : SDL_EVENT_GAMEPAD_BUTTON_UP;
    e.gbutton.which = who; e.gbutton.button = (Uint8)b; e.gbutton.down = down;
    return e;
}
static SDL_Event key(SDL_Keycode k, SDL_Scancode sc = SDL_SCANCODE_UNKNOWN, bool down = true) {
    SDL_Event e{};
    e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    e.key.key = k; e.key.scancode = sc;
    return e;
}
static SDL_Event mouse(int b, bool down) {
    SDL_Event e{};
    e.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
    e.button.button = (Uint8)b; e.button.x = 2; e.button.y = 2;
    return e;
}

int main() {
    set_language(Lang::De);
    FakeHost host;
    host.dir = "./";
    Pages pages(host);
    Menu m(pages, "start");
    Input in;
    const auto send = [&](const SDL_Event &e) { return in.event(e, m, 1280, 720); };
    const auto at = [&] { return m.cursor().index; };
    const int LY = SDL_GAMEPAD_AXIS_LEFTY;

    SAME(at(), 0);
    send(axis(1, LY, 32767)); send(axis(1, LY, 32000));       /* hangs at its end since it was plugged in */
    in.tick(m, SDL_GetTicks() + 5000);
    SAME(at(), 0);
    send(axis(1, LY, 0)); send(axis(1, LY, 30000));
    SAME(at(), 1);
    send(axis(1, LY, 32767));                                 /* still the same push */
    SAME(at(), 1);
    in.tick(m, SDL_GetTicks() + 500);                         /* held: goes on */
    SAME(at(), 2);
    send(axis(1, LY, 100));
    in.tick(m, SDL_GetTicks() + 5000);
    SAME(at(), 2);

    send(key(SDLK_DOWN)); SAME(at(), 3);
    send(key(SDLK_W)); SAME(at(), 2);
    send(key(SDLK_DOWN));
    send(key(SDLK_RETURN)); SAME(m.screen().id, "settings");
    send(button(1, SDL_GAMEPAD_BUTTON_EAST, true)); SAME(m.screen().id, "start");

    /* capture: a key, a mouse button, Esc, a timeout */
    m.open("keys");
    m.stand("square");
    send(key(SDLK_RETURN));
    CHECK(m.capture().active);
    send(key(SDLK_F, SDL_SCANCODE_F));
    CHECK(!m.capture().active);
    SAME(m.screen().rows[at()].slots[0], "F");
    send(key(SDLK_RETURN)); send(mouse(SDL_BUTTON_X1, true));
    SAME(m.screen().rows[at()].slots[0], "Mouse4");
    send(key(SDLK_RETURN)); send(key(SDLK_ESCAPE));
    CHECK(!m.capture().active && m.screen().id == "keys");
    send(key(SDLK_RETURN));
    in.tick(m, 1000); in.tick(m, 1000 + (Uint64)(CAPTURE_SECONDS * 1000) + 1);
    CHECK(!m.capture().active);

    m.open("pad");
    m.stand("cross");
    send(key(SDLK_RETURN));
    send(axis(2, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 30000));     /* never seen at rest: does not count */
    CHECK(m.capture().active);
    send(axis(2, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 0)); send(axis(2, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 30000));
    CHECK(!m.capture().active);
    SAME(m.screen().rows[at()].slots[0], "righttrigger");
    send(key(SDLK_RETURN)); send(button(2, SDL_GAMEPAD_BUTTON_NORTH, true));
    SAME(m.screen().rows[at()].slots[0], "y");

    /* what is held when the menu closes is kept from the game until it is let go */
    Held held;
    held.event(key(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE));
    held.event(mouse(SDL_BUTTON_LEFT, true));
    held.event(button(2, SDL_GAMEPAD_BUTTON_SOUTH, true));
    held.wait();
    CHECK(held.waiting());
    CHECK(held.event(key(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE)));  /* its repeat */
    held.event(key(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE, false));
    held.event(mouse(SDL_BUTTON_LEFT, false));
    CHECK(held.waiting());
    held.event(button(2, SDL_GAMEPAD_BUTTON_SOUTH, false));
    CHECK(!held.waiting());
    std::puts("test_input ok");
    return 0;
}
