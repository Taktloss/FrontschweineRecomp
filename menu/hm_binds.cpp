#include "hm_binds.h"

namespace hm {
namespace {

const std::string kPlayer = "player1";

std::string one(const std::string &list, int slot) {
    const size_t comma = list.find(',');
    std::string s = slot == 0 ? list.substr(0, comma) : comma == list.npos ? "" : list.substr(comma + 1);
    const size_t from = s.find_first_not_of(" \t"), to = s.find_last_not_of(" \t");
    s = from == s.npos ? "" : s.substr(from, to - from + 1);
    return s == "None" || s == "none" ? "" : s;
}

std::string two(const std::string &a, const std::string &b) {
    const std::string first = a.empty() ? "None" : a;
    return b.empty() ? first : first + ", " + b;
}

std::string current(const Ini &ini, const Action &a, int slot) {
    if (!ini.has(kPlayer, a.line)) return slot ? a.second : a.first;
    return one(ini.get(kPlayer, a.line), slot);
}

void write(Ini &ini, const Action &a, const std::string &first, const std::string &second) {
    ini.set(kPlayer, a.line, two(first, second));
    if (a.also) ini.set(kPlayer, a.also, two(first, second));
}

/* The names of one input the runtime takes. */
bool same(const std::string &a, const std::string &b) {
    static const char *const alias[][2] = {{"Mouse1", "LMB"}, {"Mouse2", "MMB"}, {"Mouse3", "RMB"}, {"Return", "Enter"}, {"Escape", "Esc"}};
    const auto plain = [](const std::string &s) {
        for (const auto &x : alias)
            if (s == x[1]) return std::string(x[0]);
        return s;
    };
    return plain(a) == plain(b);
}

}

const std::vector<Action> &key_actions() {
    static const std::vector<Action> all = {
        {"up", Text::ActUp, "up", "ls_up", "W", "Up"},
        {"down", Text::ActDown, "down", "ls_down", "S", "Down"},
        {"left", Text::ActLeft, "left", "ls_left", "A", "Left"},
        {"right", Text::ActRight, "right", "ls_right", "D", "Right"},
        {"cross", Text::ActCross, "cross", nullptr, "LMB", "X"},
        {"triangle", Text::ActTriangle, "triangle", nullptr, "RMB", "Backspace"},
        {"circle", Text::ActCircle, "circle", nullptr, "E", ""},
        {"square", Text::ActSquare, "square", nullptr, "Space", ""},
        {"l1", Text::ActL1, "l1", nullptr, "Q", ""},
        {"r1", Text::ActR1, "r1", nullptr, "R", ""},
        {"l2", Text::ActL2, "l2", nullptr, "C", ""},
        {"r2", Text::ActR2, "r2", nullptr, "V", ""},
        {"start", Text::ActStart, "start", nullptr, "Return", "Escape"},
        {"select", Text::ActSelect, "select", nullptr, "Right Shift", ""},
        {"rs_up", Text::ActCamUp, "rs_up", nullptr, "", ""},
        {"rs_down", Text::ActCamDown, "rs_down", nullptr, "", ""},
        {"rs_left", Text::ActCamLeft, "rs_left", nullptr, "", ""},
        {"rs_right", Text::ActCamRight, "rs_right", nullptr, "", ""},
    };
    return all;
}

const std::vector<Action> &pad_actions() {
    static const std::vector<Action> all = {
        {"up", Text::ActUp, "up", nullptr, "dpup", ""},
        {"down", Text::ActDown, "down", nullptr, "dpdown", ""},
        {"left", Text::ActLeft, "left", nullptr, "dpleft", ""},
        {"right", Text::ActRight, "right", nullptr, "dpright", ""},
        {"cross", Text::ActCross, "cross", nullptr, "a", ""},
        {"triangle", Text::ActTriangle, "triangle", nullptr, "y", ""},
        {"circle", Text::ActCircle, "circle", nullptr, "b", ""},
        {"square", Text::ActSquare, "square", nullptr, "x", ""},
        {"l1", Text::ActL1, "l1", nullptr, "leftshoulder", ""},
        {"r1", Text::ActR1, "r1", nullptr, "rightshoulder", ""},
        {"l2", Text::ActL2, "l2", nullptr, "lefttrigger", ""},
        {"r2", Text::ActR2, "r2", nullptr, "righttrigger", ""},
        {"start", Text::ActStart, "start", nullptr, "start", ""},
        {"select", Text::ActSelect, "select", nullptr, "back", ""},
        {"ls_up", Text::ActStickUp, "ls_up", nullptr, "lefty-", ""},
        {"ls_down", Text::ActStickDown, "ls_down", nullptr, "lefty+", ""},
        {"ls_left", Text::ActStickLeft, "ls_left", nullptr, "leftx-", ""},
        {"ls_right", Text::ActStickRight, "ls_right", nullptr, "leftx+", ""},
    };
    return all;
}

std::string key_bound(const Ini &ini, const Action &a, int slot) { return current(ini, a, slot); }

void bind_key(Ini &ini, const Action &a, int slot, const std::string &input) {
    if (!input.empty()) {
        for (const Action &other : key_actions()) {
            std::string v[2] = {current(ini, other, 0), current(ini, other, 1)};
            bool hit = false;
            for (int i = 0; i < 2; i++)
                if (!v[i].empty() && same(v[i], input) && !(&other == &a && i == slot)) v[i].clear(), hit = true;
            if (hit) write(ini, other, v[0], v[1]);
        }
    }
    std::string v[2] = {current(ini, a, 0), current(ini, a, 1)};
    v[slot ? 1 : 0] = input;
    write(ini, a, v[0], v[1]);
}

void reset_keys(Ini &ini) {
    for (const Action &a : key_actions()) write(ini, a, a.first, a.second);
}

std::string pad_section(const Ini &ini, const std::string &guid) {
    const std::string own = "mapping." + guid;
    return !guid.empty() && ini.has(own) ? own : "mapping";
}

std::string pad_bound(const Ini &ini, const std::string &section, const Action &a) {
    if (ini.has(section, a.line)) return one(ini.get(section, a.line), 0);
    if (section != "mapping" && ini.has("mapping", a.line)) return one(ini.get("mapping", a.line), 0);
    return a.first;
}

void bind_pad(Ini &ini, const std::string &section, const Action &a, const std::string &input) {
    if (!input.empty())
        for (const Action &other : pad_actions())
            if (&other != &a && pad_bound(ini, section, other) == input) ini.set(section, other.line, "none");
    ini.set(section, a.line, input.empty() ? "none" : input);
}

void reset_pad(Ini &ini, const std::string &section) {
    for (const Action &a : pad_actions()) ini.set(section, a.line, a.first);
}

}
