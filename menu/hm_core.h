/* What the menu shows and where its one cursor stands. No SDL, no ImGui, no game: a Source says what the rows are
 * and does what they ask for. Coordinates are those of a picture of 1280 x 720; the drawing scales it. */
#ifndef HM_CORE_H
#define HM_CORE_H

#include <string>
#include <vector>

namespace hm {

enum class Key { Up, Down, Left, Right, Accept, Back, TabPrev, TabNext, Clear };
enum class Device { Keyboard, Gamepad, Mouse };
enum class Kind { Action, Switch, Choice, Bind, Info };     /* from Info on only to read */
enum class Zone { Tabs, Rows };

struct Row {
    std::string id, label, value, help;
    Kind kind = Kind::Action;
    bool on = false;                  /* Switch */
    bool enabled = true;
    bool restart = false;             /* takes effect with the next start */
    bool accepts = false;             /* Choice: accept does not step on but goes to the source */
    std::string confirm;              /* asked before it is done: a second press does it */
    std::vector<std::string> slots;   /* Bind: the inputs of the action, by the names of the ini files */
};

struct Tab { std::string id, label; };

/* One function of the game on the overview of the controls: what it is called there and all it is on. */
struct Use {
    std::string what;
    int hue = 0;
    std::vector<std::string> inputs;
};

struct Screen {
    std::string id, title;
    bool diagram = false;      /* the overview of the controls: its rows are on top, the drawings below */
    bool tank = false;         /* left and right turn the hog on the spot */
    std::vector<Use> keys, pad;
    bool start = false;        /* the first page: title and few large entries */
    bool pad_binds = false;    /* the slots are those of a gamepad */
    std::vector<Tab> tabs;     /* without the way back, which the menu adds */
    std::vector<Row> rows;
    std::string empty;         /* said when there are no rows */
    std::string status;        /* the line at the bottom */
    std::string note;          /* said instead of the help of the row, when something is wrong or going on */
    float progress = -1;       /* 0 to 1 draws a bar under the rows */
};

/* Waiting for the player to press what an action should be on. */
struct Capture {
    bool active = false, pad = false;
    std::string screen, row, label;
    int slot = 0;
};

class Menu;

class Source {
public:
    virtual ~Source() = default;
    virtual Screen screen(const std::string &id, const std::string &tab) = 0;
    virtual void change(Menu &, const std::string &screen, const std::string &row, int dir) = 0;
    virtual void accept(Menu &, const std::string &screen, const std::string &row) = 0;
    virtual void leave(Menu &) = 0;   /* back on the first page */
    /* A slot of an action gets an input, "" empties it. guid: of the gamepad that was pressed. */
    virtual void bind(const std::string &screen, const std::string &row, int slot, const std::string &input, const std::string &guid) = 0;
};

struct Rect {
    float x, y, w, h;
    bool has(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};
struct Hit { Zone zone; int index; Rect r; };
/* Drawn where the letters end: the way back, or the two ways out of a capture. */
enum class Press { Back, Cancel, Clear };
struct Button { Press press; Rect r; };

struct Cursor { Zone zone = Zone::Rows; int index = -1; };

constexpr double CAPTURE_SECONDS = 6;

class Menu {
public:
    Menu(Source &source, const std::string &first);

    void key(Key k, Device d);
    void mouse_move(float x, float y);
    void click(float x, float y);
    void right_click(float x, float y);
    void wheel(int dir);

    void open(const std::string &screen, const std::string &tab = "");
    void back();
    void reset();              /* to the first page */
    void refresh();            /* ask the source again; the cursor stays on its row */
    /* The window is to be closed: true when that needs no question, or the question was there already. Else it is asked
     * now, on this row of the first page. */
    bool may_close(const std::string &row);
    void stand(const std::string &row);   /* put the cursor there, if it is among the rows */

    void start_capture();                 /* for the slot the cursor is on */
    const Capture &capture() const { return capture_; }
    void captured(const std::string &input, const std::string &guid = "");
    void cancel_capture() { capture_.active = false; }

    const Screen &screen() const { return now_; }
    const Cursor &cursor() const { return at_.cursor; }
    int open_tab() const { return tab_index(); }  /* counted with the way back at 0 */
    const std::string &tab() const { return at_.tab; }
    int first_row() const { return at_.scroll; }
    int visible_rows() const;
    int slot() const { return slot_; }
    size_t depth() const { return stack_.size() + 1; }
    Device device() const { return device_; }
    void used(Device d) { device_ = d; }   /* the menu was opened with it */
    bool asking() const { return !asked_.empty(); }
    std::string help() const;
    std::vector<Hit> hits() const;
    static Rect slot_rect(const Rect &row, int slot, int slots);
    void place_buttons(const std::vector<Button> &b) const { buttons_ = b; }   /* told by the one that draws */
    const Button *button_at(float x, float y) const;
    bool over(const Rect &r) const { return device_ == Device::Mouse && r.has(mx_, my_); }

private:
    struct Place {
        std::string screen, tab, row;
        Cursor cursor;
        int scroll = 0;
    };
    int tab_index() const;
    int tab_count() const { return now_.tabs.empty() ? 0 : (int)now_.tabs.size() + 1; }
    bool can_stand(int row) const;
    int near_row(int from, int dir) const;
    void set_row(int row);
    void set_tab(int index);
    void step(int dir);
    void act();
    void turn(int dir);
    void show();
    void keep_scroll();
    int hit_slot(const Rect &row, int slots, float x) const;

    Source &source_;
    Screen now_;
    Place at_;
    std::vector<Place> stack_;
    std::string asked_;
    mutable std::vector<Button> buttons_;
    Capture capture_;
    Device device_ = Device::Keyboard;
    int slot_ = 0;
    float mx_ = -1, my_ = -1;
};

}
#endif
