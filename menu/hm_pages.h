/* The pages of the menu, the same before the start and inside the game. What the computer and the game can do is
 * behind Host; the mods come through recomp-ui's own interface to them. */
#ifndef HM_PAGES_H
#define HM_PAGES_H

#include <map>
#include <memory>

#include "hm_binds.h"
#include "hm_core.h"
#include "hm_pads.h"
#include "hm_room.h"
#include "recomp_launcher.h"

namespace hm {

enum class Set { Fullscreen, Vsync, Volume, AudioDevice, Smooth };
struct Choice { std::vector<std::string> names; int now = 0; };
Choice volume_choice(int percent);      /* in steps of 5 */

class Host {
public:
    virtual ~Host() = default;
    virtual bool in_game() const { return false; }
    virtual bool netplay() const { return false; }
    virtual bool has_start_menu() const { return true; }        /* the next start of the program shows it */
    virtual const RecompLauncherCModProvider *mods() const { return nullptr; }

    virtual bool has(Set) const { return false; }
    virtual Choice get(Set) const { return {}; }
    virtual void set(Set, int) {}

    /* option null: the switch itself, "true" or "false" */
    virtual bool mod_set(const std::string &package, const std::string &feature, const char *option, const std::string &value) = 0;
    virtual bool mod_live(const std::string &, const std::string &) const { return false; }
    virtual std::string mod_error() const { return ""; }

    /* What the running game can change although the mod behind it cannot. */
    enum class Live { Hd, Aspect, Precision };
    virtual bool can(Live) const { return false; }
    virtual void set_hd(int /*times; 0: the originals*/) {}
    virtual void set_aspect(const std::string & /* "4:3", "16:9" or "21:9" */) {}
    virtual void set_precision(bool) {}

    virtual bool original() const { return false; }              /* the look of the console instead of the improvements */
    virtual void set_original(bool) {}
    virtual bool soft_shadows() const { return false; }         /* smooth discs instead of the game's shadow tile */
    virtual void set_soft_shadows(bool) {}

    virtual std::string folder() const { return ""; }            /* of the program, with the ini files; ends in a slash */
    virtual std::string pad_guid() const { return ""; }          /* of the gamepad in use */
    virtual void bindings_changed() {}
    virtual std::vector<PadInfo> pads() const { return {}; }
    virtual uint32_t used_pad() const { return 0; }              /* the gamepad that pressed last here */

    virtual void language_changed() {}
    virtual std::string disc() const { return ""; }              /* its path; empty: none */
    virtual bool has_kept() const { return false; }              /* where the player left off is saved, and can go on */
    virtual bool choose_disc(const std::string &) { return true; } /* false: not the disc of this game */

    /* Online play. No room: the page is not offered. */
    virtual Room *room() { return nullptr; }
    virtual std::string net_version() const { return ""; }
    virtual std::string net_name() const { return ""; }          /* of this computer, for the list of participants */
    virtual std::vector<std::string> addresses() const { return {}; }
    virtual std::string clipboard() const { return ""; }
    virtual std::string net_status() const { return ""; }        /* in a running online game */

    enum class Go { Play, Continue, Resume, MainMenu, OldMenu, Quit, Online };
    virtual void go(Go) = 0;
};

class Pages : public Source {
public:
    explicit Pages(Host &host) : host_(host) {}
    Screen screen(const std::string &id, const std::string &tab) override;
    void change(Menu &, const std::string &screen, const std::string &row, int dir) override;
    void accept(Menu &, const std::string &screen, const std::string &row) override;
    void leave(Menu &) override;
    void bind(const std::string &screen, const std::string &row, int slot, const std::string &input, const std::string &guid) override;
    void say(const std::string &message) { message_ = message; }
    /* The address of the host, typed on a keyboard; "" takes the last character away. */
    void type(const std::string &text);
    void room_changed(Menu &);          /* after Room::tick() said so */

    /* Before the start: the picture features a running game can change must be part of it, else a change waits for the
     * next start. Each is switched on only so that it does nothing until the player chooses. */
    void arm_live_features();

private:
    struct Feature { RecompLauncherCModFeature f; std::vector<RecompLauncherCModOption> options; };
    void read_mods();
    const Feature *find(const std::string &feature) const;
    bool enabled(const Feature &) const;
    std::string value(const Feature &, const std::string &option) const;
    void set_mod(const Feature &, const char *option, const std::string &value);

    /* A row whose values are one option of a mod, or "not switched on". */
    struct Pick;
    static const std::vector<Pick> &picks();
    const Pick *pick(const std::string &id) const;
    int picked(const Pick &, const Feature &) const;
    void set_pick(const Pick &, const Feature &, int to);
    void add_pick(Screen &, const char *id);
    void add_switch(Screen &, const char *feature, Text label, Text help);
    void add_set(Screen &, Set, Text label, Text help);
    std::string aspect_now() const;
    bool precision_now() const;

    void picture(Screen &), sound(Screen &), controls(Screen &), game(Screen &), binds(Screen &, bool pad);
    void cheats(Screen &);
    void online(Screen &);
    void room_rows(Screen &);
    std::string address() const;
    void set_address(const std::string &);
    void connect(Menu &);
    void preview(Screen &);
    void players(Screen &);
    void player_change(const std::string &row, int dir);
    void player_take(const std::string &row);
    void files(Screen &, const std::string &folder);

    Host &host_;
    std::vector<std::unique_ptr<Feature>> features_;
    std::map<std::string, std::string> posted_;   /* in the game a change is done a moment later */
    std::string message_, folder_;
    int letter_ = 1;                              /* of the on-screen address entry */
    bool armed_ = false;                          /* the overview shows the controls with a weapon */
};

}
#endif
