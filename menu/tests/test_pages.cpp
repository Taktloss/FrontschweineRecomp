/* Every row does what its label says: what reaches the computer and the mods. */
#include <cstdlib>
#include <fstream>

#include "../hm_ini.h"
#include "../hm_mods.h"
#include "check.h"
#include "fake_host.h"

using namespace hm;

static void turn(Menu &m, const std::string &row, Key way = Key::Right) {
    m.stand(row);
    SAME(m.screen().rows[m.cursor().index].id, row);
    m.key(way, Device::Keyboard);
}
static const Row &find(const Menu &m, const std::string &id) {
    for (const Row &r : m.screen().rows)
        if (r.id == id) return r;
    std::cerr << "no row " << id << "\n";
    std::exit(1);
}

int main() {
    set_language(Lang::De);
    const char *at = std::getenv("HM_TEST_DIR");
    FakeHost host;
    host.dir = std::string(at ? at : ".") + "/";
    Pages pages(host);
    pages.arm_live_features();
    CHECK(host.find("image-filtering")->on && host.find("post-processing")->on && host.find("crt-filter")->on);
    SAME(host.option("image-filtering", "texture_filtering"), "default");

    Menu m(pages, "start");
    m.open("settings", "picture");
    m.key(Key::Right, Device::Keyboard);
    turn(m, "resolution");
    SAME(host.option("internal-resolution", "resolution"), "5x");
    turn(m, "aspect");
    SAME(host.option("widescreen", "aspect"), "21:9");
    turn(m, "aspect");
    CHECK(!host.find("widescreen")->on && host.aspect == "4:3");
    turn(m, "aspect");
    CHECK(host.find("widescreen")->on && host.aspect == "16:9");
    turn(m, "hd");
    CHECK(host.find("hd-textures")->on && host.hd == 2);
    SAME(host.option("hd-textures", "enlarge"), "2x");
    turn(m, "hd", Key::Left);
    CHECK(!host.find("hd-textures")->on && host.hd == 0);
    turn(m, "filter");
    SAME(host.option("image-filtering", "texture_filtering"), "bilinear");
    turn(m, "shadows");
    CHECK(host.shadows && find(m, "shadows").on);
    turn(m, "precision");
    SAME(host.option("pgxp", "geometry"), "false");
    SAME(host.option("pgxp", "perspective"), "false");
    CHECK(host.find("pgxp")->on && !host.precision);
    turn(m, "antialias");
    SAME(host.option("post-processing", "antialiasing"), "fxaa");
    turn(m, "bloom");
    SAME(host.option("post-processing", "bloom"), "on");
    turn(m, "crt");
    SAME(host.option("crt-filter", "screen_model"), "crt");
    turn(m, "scanlines");
    SAME(host.option("crt-filter", "scanlines"), "on");
    turn(m, "dither");
    SAME(host.option("image-filtering", "dithering"), "fine");
    turn(m, "set:0");
    SAME(host.sets[Set::Fullscreen], 1);
    turn(m, "set:1");
    SAME(host.sets[Set::Vsync], 1);
    turn(m, "look");
    CHECK(host.plain && !find(m, "resolution").enabled && find(m, "set:0").enabled);
    CHECK(host.shadows && !find(m, "shadows").enabled);   /* stays set, and waits */
    turn(m, "look");
    CHECK(!host.plain && find(m, "resolution").enabled);

    m.open("settings", "sound");
    m.key(Key::Right, Device::Keyboard);
    turn(m, "set:2");
    SAME(host.sets[Set::Volume], 17);
    turn(m, "set:3");
    SAME(host.sets[Set::AudioDevice], 1);
    turn(m, "switch:cd-audio-smoothing");
    CHECK(!host.find("cd-audio-smoothing")->on);
    turn(m, "switch:enhanced-audio");
    CHECK(host.find("enhanced-audio")->on);

    m.open("settings", "controls");
    m.key(Key::Right, Device::Keyboard);
    turn(m, "mouse");
    SAME(host.option("free-look", "mouse_speed"), "125");
    turn(m, "stick", Key::Left);
    SAME(host.option("free-look", "stick_speed"), "75");
    turn(m, "invert");
    SAME(host.option("free-look", "invert_y"), "true");
    CHECK(find(m, "aim").on);
    turn(m, "aim");
    SAME(host.option("free-look", "aim"), "false");
    CHECK(!find(m, "aim").on);
    SAME(find(m, "walk").value, "Modern");
    turn(m, "walk");
    SAME(host.option("free-look", "walk"), "classic");
    SAME(find(m, "walk").value, "Klassisch");
    turn(m, "walk");
    SAME(host.option("free-look", "walk"), "modern");
    turn(m, "switch:free-look");
    CHECK(!host.find("free-look")->on);
    CHECK(m.screen().rows.size() == 5);             /* its settings go with it */
    turn(m, "switch:free-look");

    /* the overview of the controls: what each button does, on what it is bound to now */
    {
        std::remove((host.dir + "keybinds.ini").c_str());
        std::remove((host.dir + "input.ini").c_str());
        const auto on = [&](const std::vector<Use> &all, const std::string &what) {
            for (const Use &u : all)
                if (u.what == what) return u.inputs.empty() ? std::string() : u.inputs[0];
            return std::string("-");
        };
        m.open("settings", "controls");
        m.key(Key::Right, Device::Keyboard);
        m.stand("preview");
        m.key(Key::Accept, Device::Keyboard);
        SAME(m.screen().id, "preview");
        CHECK(m.screen().diagram && !m.screen().tank && m.screen().rows.size() == 2);
        SAME(on(m.screen().keys, "Springen"), "Space");
        SAME(on(m.screen().keys, "Waffen"), "E");
        SAME(on(m.screen().keys, "Aktion"), "LMB");
        SAME(on(m.screen().pad, "Springen"), "x");
        SAME(on(m.screen().pad, "Laufen"), "dpup");
        SAME(on(m.screen().keys, "H\xC3\xB6her zielen"), "-");
        turn(m, "walk");
        CHECK(m.screen().tank);
        SAME(on(m.screen().pad, "Drehen & laufen"), "dpup");
        turn(m, "walk");
        CHECK(!m.screen().tank);
        turn(m, "pview");
        CHECK(m.screen().tank);                     /* with a weapon the hog turns as the game has it */
        SAME(on(m.screen().keys, "Feuern"), "LMB");
        SAME(on(m.screen().pad, "H\xC3\xB6her zielen"), "rightshoulder");
        turn(m, "pview");
        Ini ini = Ini::load(host.dir + "keybinds.ini");
        ini.set("player1", "square", "F");
        CHECK(ini.save(host.dir + "keybinds.ini"));
        m.refresh();
        SAME(on(m.screen().keys, "Springen"), "F");
        std::remove((host.dir + "keybinds.ini").c_str());
        m.back();
        SAME(m.screen().id, "settings");
    }

    m.open("settings", "game");
    m.key(Key::Right, Device::Keyboard);
    for (const char *id : {"intro-skip", "ntsc-60hz", "instant-loading", "fast-ai"}) {
        const bool before = host.find(id)->on;
        turn(m, std::string("switch:") + id);
        CHECK(host.find(id)->on != before);
    }
    turn(m, "overclock");
    SAME(host.option("cpu-overclock", "percent"), "300");
    turn(m, "language");
    SAME(std::string(T(Text::Play)), "Play");
    turn(m, "language");

    /* cheats: off until asked for, and each row sets its own */
    m.open("settings", "cheats");
    m.key(Key::Right, Device::Keyboard);
    CHECK(m.screen().rows.size() == 4);             /* the mission needs a running game */
    for (const char *id : {"time", "health", "ammo", "points"}) {
        const std::string row = std::string("cheat_") + id;
        CHECK(!find(m, row).on);
        turn(m, row);
        SAME(host.option("cheats", id), "true");
        CHECK(find(m, row).on);
        turn(m, row);
        SAME(host.option("cheats", id), "false");
    }
    host.inside = true;
    m.open("settings", "cheats");
    m.key(Key::Right, Device::Keyboard);
    SAME(find(m, "cheat_mission").value, std::string(T(Text::Off)));
    turn(m, "cheat_mission");
    SAME(host.calls.back(), "cheats/mission=1");
    turn(m, "cheat_mission", Key::Left);
    SAME(host.calls.back(), "cheats/mission=keep");
    turn(m, "cheat_mission", Key::Left);
    SAME(host.calls.back(), "cheats/mission=25");
    host.inside = false;

    /* bindings: the file is written and the game told */
    std::remove((host.dir + "keybinds.ini").c_str());
    std::remove((host.dir + "input.ini").c_str());
    m.open("keys");
    m.stand("square");
    m.key(Key::Accept, Device::Keyboard);
    CHECK(m.capture().active && !m.capture().pad);
    m.captured("F");
    SAME(Ini::load(host.dir + "keybinds.ini").get("player1", "square"), "F");
    SAME(find(m, "square").slots[0], "F");
    m.key(Key::Right, Device::Keyboard);
    m.key(Key::Accept, Device::Keyboard);
    m.captured("Mouse4");
    SAME(Ini::load(host.dir + "keybinds.ini").get("player1", "square"), "F, Mouse4");
    m.key(Key::Clear, Device::Keyboard);
    SAME(Ini::load(host.dir + "keybinds.ini").get("player1", "square"), "F");
    m.stand("reset");
    m.key(Key::Accept, Device::Keyboard);
    m.key(Key::Accept, Device::Keyboard);
    SAME(Ini::load(host.dir + "keybinds.ini").get("player1", "square"), "Space");
    CHECK(host.reloads == 4);
    m.open("pad");
    m.stand("cross");
    m.key(Key::Accept, Device::Gamepad);
    CHECK(m.capture().active && m.capture().pad);
    m.captured("y", "0300");
    SAME(Ini::load(host.dir + "input.ini").get("mapping", "cross"), "y");
    SAME(Ini::load(host.dir + "input.ini").get("mapping", "triangle"), "none");

    {   /* a wrong disc is refused, the right one taken */
        FakeHost h;
        h.disc_path = "";
        Pages p(h);
        Menu s(p, "start");
        SAME(s.screen().rows[s.cursor().index].id, "play");
        s.key(Key::Accept, Device::Keyboard);
        SAME(s.screen().id, "files");
        p.accept(s, "files", "file:/x/wrong.cue");
        CHECK(h.disc_path.empty() && s.screen().id == "files");
        p.accept(s, "files", "file:/x/right.cue");
        CHECK(h.disc_path == "/x/right.cue" && s.screen().id == "start" && h.gone.empty());
    }
    {   /* online: the pages of the room, an address typed by keys and by the rows */
        FakeHost h;
        h.dir = host.dir;
        std::remove((h.dir + "menu.ini").c_str());
        Pages p(h);
        Menu s(p, "start");
        s.open("online");
        s.open("join");
        CHECK(!find(s, "connect").enabled);
        turn(s, "letter");
        s.key(Key::Accept, Device::Gamepad);
        SAME(find(s, "address").value, "2");
        p.type("7.0.0.1");
        p.type("");
        p.type("1");
        s.refresh();
        SAME(find(s, "address").value, "27.0.0.1");
        s.stand("erase");
        s.key(Key::Accept, Device::Gamepad);
        SAME(find(s, "address").value, "27.0.0.");
        SAME(Ini::load(h.dir + "menu.ini").get("", "address"), "27.0.0.");
        s.open("online");
        s.stand("host");
        s.key(Key::Accept, Device::Keyboard);
        SAME(s.screen().id, "host");
        CHECK(h.rm.state() == Room::State::Hosting && !find(s, "net-start").enabled);
        turn(s, "owner:1");
        SAME(find(s, "owner:1").value, "Gastgeber");      /* nobody else there */
        h.rm.leave();
    }
    {   /* what an online match takes over from the mod it switches off */
        FakeHost h;
        static std::string taken;
        taken.clear();
        hand_over(h.mods(), "free-look", [](const char *id, const char *value) {
            taken += std::string(id ? id : "on") + "=" + value + " ";
        });
        SAME(taken, "on=true mouse_speed=100 stick_speed=100 invert_y=false aim=true walk=modern ");
    }
    {   /* what has to wait says so */
        FakeHost h;
        h.inside = true;
        Pages p(h);
        Menu s(p, "start");
        s.open("settings", "game");
        CHECK(find(s, "overclock").restart && find(s, "switch:instant-loading").restart);
        s.open("settings", "picture");
        CHECK(!find(s, "resolution").restart && find(s, "hd").restart);
        h.hd_ready = true;
        s.refresh();
        CHECK(!find(s, "hd").restart);
    }
    std::puts("test_pages ok");
    return 0;
}
