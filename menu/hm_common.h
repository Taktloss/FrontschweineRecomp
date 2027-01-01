/* What the menu before the start and the one inside the game share. */
#ifndef HM_COMMON_H
#define HM_COMMON_H

#include <SDL3/SDL.h>

#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "hm_draw.h"
#include "hm_pages.h"
#include "hm_text.h"

struct ImGuiContext;

namespace hm {

std::string program_folder();           /* ends in a slash */
/* Language, volume, look and shadows live in menu.ini beside the program: the runtime forgets the last two. */
void load_language();
void save_language();
int saved_volume();                     /* -1: none saved */
void save_volume(int percent);
bool saved_original();
void save_original(bool original);
bool saved_soft_shadows();
void save_soft_shadows(bool on);
void put_environment(const char *name, const char *value);     /* null: take it away */
/* What the game that starts next loads: the automatic save, or nothing. */
void go_on_where_left(bool yes);
std::string key_name(const std::string &);      /* what is printed on the key in the player's layout */

/* Keys, gamepads and the mouse -> the menu. Everything on the main thread. */
class Input {
public:
    /* true: the menu used it. Size of the window in its own units, for the mouse. */
    bool event(const SDL_Event &, Menu &, float window_w, float window_h);
    void tick(Menu &, Uint64 now_ms);     /* a held direction goes on by itself, a capture runs out */
    void clear();
    Pad pad() const { return pad_; }
    const std::string &pad_guid() const { return guid_; }      /* of the gamepad last used here, else empty */
    float capture_left() const { return left_; }
    void used(SDL_JoystickID);            /* this gamepad is the one in use */
    SDL_JoystickID pad_id() const { return id_; }

private:
    void look_at_axes();
    void press(Menu &, Key, Uint64 now);
    bool capture(const SDL_Event &, Menu &, float window_w, float window_h);
    int held_ = -1;                       /* the direction that is held on a gamepad */
    SDL_JoystickID held_by_ = 0;
    Uint64 next_ = 0, capture_since_ = 0;
    float left_ = 1;
    std::map<std::pair<SDL_JoystickID, int>, bool> rested_;    /* axes that may count */
    struct Stick { SDL_JoystickID id; int axis; float at; };
    std::vector<Stick> sticks_;
    Pad pad_ = Pad::Xbox;
    std::string guid_;
    SDL_JoystickID id_ = 0;
};

/* What is still held when the menu closes must not reach the game: neither as a button that is down, nor as the
 * repeats of a key. */
class Held {
public:
    bool event(const SDL_Event &);        /* every event; true: a repeat of something that has to be let go first */
    void wait() { wait_ = down_; }        /* the menu closes */
    void forget() { wait_.clear(); }
    bool waiting() const { return !wait_.empty(); }
    bool button(SDL_JoystickID pad, int b) const { return down_.count({(int)pad + 1, b}) != 0; }

private:
    std::set<std::pair<int, int>> down_, wait_;   /* {0, scancode}, {-1, mouse button} or {gamepad + 1, button} */
};

/* An ImGui context of our own, for the time one menu is open. Never leaves another one switched. */
class Canvas {
public:
    ~Canvas() { close(); }
    bool draw(const Menu &, const View &);  /* into the bound framebuffer; the caller sets the viewport */
    void close();
    bool is_open() const { return context_ != nullptr; }

private:
    bool open();
    ImGuiContext *context_ = nullptr;
    Fonts fonts_{};
    float scale_ = 0;
};

}
#endif
