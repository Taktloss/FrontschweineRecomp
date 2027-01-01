/* Whose gamepad reaches the game, and the page where it is chosen. */
#include <cstdio>
#include <cstdlib>

#include "check.h"
#include "fake_host.h"

using namespace hm;
using Ids = std::vector<uint32_t>;

static const Row &find(const Menu &m, const std::string &id) {
    for (const Row &r : m.screen().rows)
        if (r.id == id) return r;
    std::cerr << "no row " << id << "\n";
    std::exit(1);
}

int main() {
    set_language(Lang::De);
    const char *at = std::getenv("HM_TEST_DIR");
    const std::string dir = std::string(at ? at : ".") + "/", ini = dir + "menu.ini";
    std::remove(ini.c_str());
    const std::vector<PadInfo> four{{1, "a", "Pad A"}, {2, "a", "Pad A"}, {3, "b", "Pad B"}, {4, "c", "Pad C"}};
    PadSettings s;
    CHECK(!s.strict && pad_key(four, 1) == "a#2" && pad_key(four, 2) == "b#1");
    SAME(pad_label(four, 1), "Pad A (2)");
    SAME(pad_label(four, 2), "Pad B");

    s.strict = true;
    /* no pad: the port stays as it is. A single one always plays, also when port 1 is set to the keyboard */
    CHECK(route_pads({}, s, 4, 0).empty() && route_pads({four[0]}, s, 4, 2) == (Ids{1}));
    /* one player, a menu, a computer's turn: every pad */
    CHECK(route_pads(four, s, 1, 0) == (Ids{1, 2, 3, 4}));
    CHECK(route_pads(four, s, 3, -1) == (Ids{1, 2, 3, 4}));
    CHECK(route_pads(four, s, 0, -1) == (Ids{1, 2, 3, 4}));
    /* at turn: the player's own */
    for (int t = 0; t < 4; t++) CHECK(route_pads(four, s, 4, t) == (Ids{(uint32_t)t + 1}));
    /* more players than pads: those without one take any */
    const std::vector<PadInfo> two{four[0], four[1]};
    CHECK(route_pads(two, s, 3, 1) == (Ids{2}));
    CHECK(route_pads(two, s, 3, 2) == (Ids{1, 2}));
    /* chosen pads come first, the others fill the automatic players */
    s.player[0] = "b#1";
    s.player[2] = "any";
    CHECK(assign_pads(four, s) == (std::vector<int>{2, 0, -1, 1}));
    CHECK(route_pads(four, s, 4, 0) == (Ids{3}));
    CHECK(route_pads(four, s, 4, 2) == (Ids{1, 2, 3, 4}));
    /* a chosen pad that is pulled out: every pad, not nobody */
    CHECK(route_pads(two, s, 4, 0) == (Ids{1, 2}));
    /* a pad that drops out keeps its place */
    std::vector<PadInfo> places;
    place_pads(places, four);
    place_pads(places, {four[0], four[2], four[3]});
    CHECK(places.size() == 4 && !places[1].id && pads_present(places) == 3);
    s = PadSettings();
    s.strict = true;
    CHECK(route_pads(places, s, 4, 2) == (Ids{3}) && route_pads(places, s, 4, 1) == (Ids{1, 3, 4}));
    place_pads(places, {four[0], four[2], four[3], {9, "a", "Pad A"}});
    CHECK(places.size() == 4 && places[1].id == 9);
    s.player[0] = "b#1";
    s.player[2] = "any";
    s.strict = false;
    CHECK(route_pads(four, s, 4, 1) == (Ids{1, 2, 3, 4}));
    save_pad_settings(ini, s);
    const PadSettings back = load_pad_settings(ini);
    CHECK(!back.strict && back.player[0] == "b#1" && back.player[2] == "any" && back.player[1] == "auto");
    std::remove(ini.c_str());

    /* the page */
    FakeHost host;
    host.dir = dir;
    host.plugged = two;
    Pages pages(host);
    Menu m(pages, "start");
    m.open("settings", "controls");
    m.stand("players");
    m.key(Key::Accept, Device::Gamepad);
    SAME(m.screen().id, "players");
    SAME(find(m, "player1").value, "Automatisch: Pad A (1)");
    SAME(find(m, "player3").value, "Automatisch: jedes Gamepad");
    m.stand("player3");
    host.used = 2;
    m.key(Key::Accept, Device::Gamepad);
    SAME(find(m, "player3").value, "Pad A (2)");
    SAME(find(m, "player2").value, "Automatisch: jedes Gamepad");
    m.key(Key::Accept, Device::Keyboard);      /* the keys have no pad to give */
    SAME(find(m, "player3").value, "Pad A (2)");
    m.stand("player1");
    host.used = 2;
    m.key(Key::Accept, Device::Gamepad);       /* the pad moves to this player */
    SAME(load_pad_settings(ini).player[0], "a#2");
    SAME(load_pad_settings(ini).player[2], "auto");
    m.key(Key::Right, Device::Gamepad);
    SAME(find(m, "player1").value, "jedes Gamepad");
    m.stand("turns");
    m.key(Key::Right, Device::Gamepad);
    CHECK(load_pad_settings(ini).strict);
    host.plugged.clear();
    m.refresh();
    SAME(m.screen().status, "Kein Gamepad angesteckt");
    m.key(Key::Back, Device::Gamepad);
    SAME(m.screen().id, "settings");
    std::remove(ini.c_str());
    return 0;
}
