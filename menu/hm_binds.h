/* The actions of player 1 and what they are on: keys and mouse buttons in keybinds.ini, a gamepad in input.ini.
 * The names of the inputs are those the runtime reads. */
#ifndef HM_BINDS_H
#define HM_BINDS_H

#include <string>
#include <vector>

#include "hm_ini.h"
#include "hm_text.h"

namespace hm {

struct Action {
    const char *id;
    Text label;
    /* the lines of the file it is written to; the second one follows the first */
    const char *line, *also;
    const char *first, *second;    /* as the game comes */
};

const std::vector<Action> &key_actions();
const std::vector<Action> &pad_actions();

/* slot 0 or 1; "" when empty */
std::string key_bound(const Ini &, const Action &, int slot);
/* A key drives one action: it leaves every other one first. "" empties the slot. */
void bind_key(Ini &, const Action &, int slot, const std::string &input);
void reset_keys(Ini &);

/* The section of input.ini that counts for this gamepad: its own one where there is one. */
std::string pad_section(const Ini &, const std::string &guid);
std::string pad_bound(const Ini &, const std::string &section, const Action &);
void bind_pad(Ini &, const std::string &section, const Action &, const std::string &input);
void reset_pad(Ini &, const std::string &section);

}
#endif
