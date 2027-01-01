/* The cursor, the ini files and the bindings, without a window. */
#include "../hm_binds.h"
#include "../hm_ini.h"
#include "check.h"
#include "fake_host.h"

using namespace hm;

static std::string row_at(const Menu &m) { return m.screen().rows[m.cursor().index].id; }

int main() {
    set_language(Lang::De);
    {
        FakeHost host;
        Pages pages(host);
        Menu m(pages, "start");
        SAME(row_at(m), "continue");
        m.key(Key::Up, Device::Keyboard);
        SAME(row_at(m), "quit");                     /* round */
        m.key(Key::Down, Device::Keyboard);
        m.key(Key::Down, Device::Keyboard);
        m.key(Key::Down, Device::Keyboard);
        SAME(row_at(m), "online");
        m.key(Key::Down, Device::Keyboard);
        m.key(Key::Accept, Device::Keyboard);
        SAME(m.screen().id, "settings");
        CHECK(m.cursor().zone == Zone::Tabs);
        m.key(Key::Down, Device::Keyboard);
        SAME(m.tab(), "sound");                      /* standing on a tab shows its page */
        m.key(Key::Right, Device::Keyboard);
        CHECK(m.cursor().zone == Zone::Rows);
        m.key(Key::Back, Device::Keyboard);
        CHECK(m.cursor().zone == Zone::Tabs);
        m.key(Key::Back, Device::Keyboard);
        SAME(m.screen().id, "start");
        SAME(row_at(m), "settings");                 /* where the player came from */
        m.key(Key::Accept, Device::Gamepad);
        m.key(Key::TabNext, Device::Gamepad);
        SAME(m.tab(), "sound");
        m.key(Key::TabPrev, Device::Gamepad);
        SAME(m.tab(), "picture");
        m.right_click(0, 0);
        SAME(m.screen().id, "start");
    }
    {
        FakeHost host;
        host.kept = false;
        Pages pages(host);
        Menu m(pages, "start");
        SAME(row_at(m), "play");                     /* nothing to continue: greyed and skipped */
        m.key(Key::Up, Device::Keyboard);
        SAME(row_at(m), "quit");
    }
    {   /* in the game leaving asks first */
        FakeHost host;
        host.inside = true;
        Pages pages(host);
        Menu m(pages, "start");
        m.key(Key::Up, Device::Keyboard);
        m.key(Key::Accept, Device::Keyboard);
        CHECK(m.asking() && host.gone.empty());
        m.key(Key::Accept, Device::Keyboard);
        SAME((int)host.gone.size(), 1);
        CHECK(host.gone[0] == Host::Go::Quit);
        m.key(Key::Back, Device::Keyboard);
        CHECK(host.gone.back() == Host::Go::Resume);
    }
    {   /* the mouse: hover marks, a click acts */
        FakeHost host;
        Pages pages(host);
        Menu m(pages, "start");
        const Hit play = m.hits()[1];
        m.mouse_move(1, 1);
        m.mouse_move(play.r.x + 10, play.r.y + 10);
        SAME(row_at(m), "play");
        m.click(play.r.x + 10, play.r.y + 10);
        CHECK(host.gone.size() == 1 && host.gone[0] == Host::Go::Play);
    }
    {
        Ini ini("# mine\n[player1]\ncross = X, Mouse1\nodd = 1\n\n[player2]\ncross = K\n");
        const Action &cross = key_actions()[4], &square = key_actions()[7];
        SAME(std::string(cross.id), "cross");
        SAME(key_bound(ini, cross, 0), "X");
        SAME(key_bound(ini, cross, 1), "Mouse1");
        bind_key(ini, square, 0, "LMB");             /* another name of Mouse1: it leaves cross */
        SAME(key_bound(ini, square, 0), "LMB");
        SAME(key_bound(ini, cross, 1), "");
        bind_key(ini, cross, 0, "");
        SAME(key_bound(ini, cross, 0), "");
        const std::string text = ini.text();
        CHECK(text.find("# mine") == 0 && text.find("odd = 1") != text.npos && text.find("cross = K") != text.npos);
        const Action &up = key_actions()[0];
        bind_key(ini, up, 0, "T");
        SAME(ini.get("player1", "up"), ini.get("player1", "ls_up"));   /* the stick follows the d-pad */
        reset_keys(ini);
        SAME(key_bound(ini, cross, 0), "LMB");
        SAME(key_bound(ini, cross, 1), "X");
    }
    {
        Ini ini("[mapping]\ncross = a\n\n[mapping.abc]\ncross = b\n");
        SAME(pad_section(ini, "abc"), "mapping.abc");
        SAME(pad_section(ini, "def"), "mapping");
        SAME(pad_bound(ini, "mapping.abc", pad_actions()[4]), "b");
        bind_pad(ini, "mapping.abc", pad_actions()[6], "b");      /* circle takes b */
        SAME(pad_bound(ini, "mapping.abc", pad_actions()[4]), "");
        SAME(pad_bound(ini, "mapping", pad_actions()[4]), "a");
        reset_pad(ini, "mapping.abc");
        SAME(pad_bound(ini, "mapping.abc", pad_actions()[4]), "a");
    }
    std::puts("test_core ok");
    return 0;
}
