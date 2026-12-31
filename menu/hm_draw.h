/* How the menu looks: brass plates, gears, army olive and wood, after the game's own main menu. Everything is drawn
 * here, in a picture of 1280 x 720 that is scaled to the window and, on wider screens, stands in the middle. Needs
 * Dear ImGui's draw list and nothing else of it. */
#ifndef HM_DRAW_H
#define HM_DRAW_H

#include <string>
#include <vector>

#include "hm_core.h"

struct ImDrawList;
struct ImFont;
struct ImFontAtlas;

namespace hm {

enum class Pad { Xbox, PlayStation, Nintendo };

struct View {
    float w = 1280, h = 720;          /* the window in pixels */
    double time = 0;                  /* seconds, for the gears */
    bool in_game = false;             /* the game shows through */
    Pad pad = Pad::Xbox;
    float capture_left = 1;           /* of the time to press something, 1 to 0 */
    std::string version;
    /* what is printed on the key in the player's layout; null: the name as the files have it */
    std::string (*key_name)(const std::string &) = nullptr;
};

struct Fonts { ImFont *logo, *logo_small, *title, *entry, *row, *small; };

float scale_of(float w, float h);
void to_menu(float w, float h, float px, float py, float *x, float *y);   /* window -> 1280 x 720 */
Fonts add_fonts(ImFontAtlas *, float scale);
void draw(ImDrawList *, const Fonts &, const Menu &, const View &);

/* What an input of the files is called on screen. */
std::string input_label(const std::string &input, bool pad, Pad type, std::string (*key_name)(const std::string &) = nullptr);

/* Texts that had to be cut short since the last call: the menu's own must never be. */
std::vector<std::string> take_cut();

}
#endif
