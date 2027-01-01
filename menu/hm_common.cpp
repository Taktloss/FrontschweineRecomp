#include "hm_common.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "imgui.h"
#include "imgui_impl_opengl3.h"
#include "hm_ini.h"

namespace hm {
namespace {

std::string ini_path() { return program_folder() + "menu.ini"; }
std::string saved(const char *key) { return Ini::load(ini_path()).get("", key); }

void keep(const char *key, const std::string &value) {
    Ini ini = Ini::load(ini_path());
    if (ini.get("", key) == value) return;
    ini.set("", key, value);
    ini.save(ini_path());
}

const Sint16 PUSHED = 18000, RESTING = 9000;

/* The names input.ini uses, which are those of SDL. */
const char *button_name(int button) {
    static const char *const names[] = {"a", "b", "x", "y", "back", nullptr, "start", "leftstick", "rightstick",
                                        "leftshoulder", "rightshoulder", "dpup", "dpdown", "dpleft", "dpright"};
    return button >= 0 && button < (int)(sizeof names / sizeof *names) ? names[button] : nullptr;
}

std::string axis_name(int axis, bool positive) {
    if (axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER) return "lefttrigger";
    if (axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) return "righttrigger";
    static const char *const names[] = {"leftx", "lefty", "rightx", "righty"};
    return axis >= 0 && axis < 4 ? std::string(names[axis]) + (positive ? "+" : "-") : "";
}

/* The name keybinds.ini has for a mouse button. */
std::string mouse_name(int button) {
    if (button == SDL_BUTTON_LEFT) return "LMB";
    if (button == SDL_BUTTON_RIGHT) return "RMB";
    if (button == SDL_BUTTON_MIDDLE) return "MMB";
    return button == SDL_BUTTON_X1 ? "Mouse4" : button == SDL_BUTTON_X2 ? "Mouse5" : "";
}

}

std::string program_folder() {
    const char *base = SDL_GetBasePath();
    return base ? base : "";
}

void load_language() { set_language(saved("language") == "en" ? Lang::En : Lang::De); }
void save_language() { keep("language", language_code(language())); }

int saved_volume() {
    const std::string v = saved("volume");
    if (v.empty() || v.size() > 3 || v.find_first_not_of("0123456789") != v.npos) return -1;
    return std::min(100, std::atoi(v.c_str()));
}

void save_volume(int percent) { keep("volume", std::to_string(percent)); }
bool saved_original() { return saved("look") == "original"; }
void save_original(bool original) { keep("look", original ? "original" : "enhanced"); }
bool saved_soft_shadows() { return saved("shadows") == "soft"; }
void save_soft_shadows(bool on) { keep("shadows", on ? "soft" : "game"); }

void put_environment(const char *name, const char *value) {
#ifdef _WIN32
    _putenv_s(name, value ? value : "");
#else
    if (value) setenv(name, value, 1);
    else unsetenv(name);
#endif
}

void go_on_where_left(bool yes) {
    const char *now = std::getenv("PSX_LOAD_SLOT");
    if (yes || (now && !std::strcmp(now, "auto"))) put_environment("PSX_LOAD_SLOT", yes ? "auto" : "");
}

std::string key_name(const std::string &name) {
    const SDL_Scancode sc = SDL_GetScancodeFromName(name.c_str());
    if (sc == SDL_SCANCODE_UNKNOWN) return name;
    const char *printed = SDL_GetKeyName(SDL_GetKeyFromScancode(sc, SDL_KMOD_NONE, false));
    return printed && *printed ? printed : name;
}

/* ---- input */

void Input::clear() {
    held_ = -1;
    capture_since_ = 0;
    left_ = 1;
    sticks_.clear();
    rested_.clear();
    look_at_axes();
}

/* A stick or trigger at rest says nothing by itself, so look. */
void Input::look_at_axes() {
    int n = 0;
    SDL_JoystickID *all = SDL_GetGamepads(&n);
    for (int i = 0; all && i < n; i++)
        if (SDL_Gamepad *g = SDL_GetGamepadFromID(all[i]))
            for (int a = 0; a < SDL_GAMEPAD_AXIS_COUNT; a++)
                rested_[{all[i], a}] = std::abs((int)SDL_GetGamepadAxis(g, (SDL_GamepadAxis)a)) < RESTING;
    SDL_free(all);
}

bool Held::event(const SDL_Event &e) {
    const auto pad = [&] { return std::pair<int, int>((int)e.gbutton.which + 1, e.gbutton.button); };
    switch (e.type) {
    case SDL_EVENT_KEY_DOWN: down_.insert({0, e.key.scancode}); return wait_.count({0, e.key.scancode}) != 0;
    case SDL_EVENT_KEY_UP: down_.erase({0, e.key.scancode}); wait_.erase({0, e.key.scancode}); return false;
    case SDL_EVENT_MOUSE_BUTTON_DOWN: down_.insert({-1, e.button.button}); return false;
    case SDL_EVENT_MOUSE_BUTTON_UP: down_.erase({-1, e.button.button}); wait_.erase({-1, e.button.button}); return false;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN: down_.insert(pad()); return false;
    case SDL_EVENT_GAMEPAD_BUTTON_UP: down_.erase(pad()); wait_.erase(pad()); return false;
    case SDL_EVENT_GAMEPAD_REMOVED:
        for (auto *s : {&down_, &wait_})
            for (auto i = s->begin(); i != s->end();) i = i->first == (int)e.gdevice.which + 1 ? s->erase(i) : std::next(i);
        return false;
    default: return false;
    }
}

void Input::used(SDL_JoystickID id) {
    const SDL_GamepadType t = SDL_GetGamepadTypeForID(id);
    pad_ = t == SDL_GAMEPAD_TYPE_PS3 || t == SDL_GAMEPAD_TYPE_PS4 || t == SDL_GAMEPAD_TYPE_PS5 ? Pad::PlayStation
         : t >= SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO && t <= SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR ? Pad::Nintendo : Pad::Xbox;
    char guid[33] = "";
    SDL_GUIDToString(SDL_GetGamepadGUIDForID(id), guid, sizeof guid);
    guid_ = guid;
    id_ = id;
}

void Input::press(Menu &m, Key k, Uint64 now) {
    m.key(k, Device::Gamepad);
    if (k == Key::Up || k == Key::Down || k == Key::Left || k == Key::Right) {
        held_ = (int)k;
        next_ = now + 420;
    }
}

void Input::tick(Menu &m, Uint64 now) {
    if (m.capture().active) {
        held_ = -1;
        if (!capture_since_) {
            capture_since_ = now;
            look_at_axes();         /* a gamepad plugged in since: its first pull of a trigger counts */
        }
        left_ = 1 - (float)((now - capture_since_) / (CAPTURE_SECONDS * 1000));
        if (left_ <= 0) m.cancel_capture();
        return;
    }
    capture_since_ = 0;
    left_ = 1;
    if (held_ < 0 || now < next_) return;
    m.key((Key)held_, Device::Gamepad);
    next_ = now + 95;
}

/* What is pressed while an action waits for its input. */
bool Input::capture(const SDL_Event &e, Menu &m, float ww, float wh) {
    const bool pad = m.capture().pad;
    switch (e.type) {
    case SDL_EVENT_KEY_DOWN: {
        if (e.key.repeat) return true;
        if (e.key.key == SDLK_ESCAPE) m.key(Key::Back, Device::Keyboard);
        else if (e.key.key == SDLK_DELETE) m.key(Key::Clear, Device::Keyboard);
        else if (!pad) {
            const std::string name = SDL_GetScancodeName(e.key.scancode);
            /* the file keeps two inputs with a comma between them and takes these two as the start of a remark */
            if (!name.empty() && name.find_first_of(",;#") == name.npos) m.captured(name);
        }
        return true;
    }
    case SDL_EVENT_MOUSE_BUTTON_DOWN: {
        float x, y;
        to_menu(ww, wh, e.button.x, e.button.y, &x, &y);
        if (m.button_at(x, y)) m.click(x, y);
        else if (!pad && !mouse_name(e.button.button).empty()) m.captured(mouse_name(e.button.button));
        return true;
    }
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        used(e.gbutton.which);
        if (pad && button_name(e.gbutton.button)) m.captured(button_name(e.gbutton.button), guid_);
        else if (!pad && e.gbutton.button == SDL_GAMEPAD_BUTTON_EAST) m.cancel_capture();
        return true;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
        const std::pair<SDL_JoystickID, int> axis{e.gaxis.which, e.gaxis.axis};
        const int v = e.gaxis.value;
        if (std::abs(v) < RESTING) rested_[axis] = true;
        else if (pad && std::abs(v) > PUSHED && rested_[axis]) {
            rested_[axis] = false;
            used(e.gaxis.which);
            const std::string name = axis_name(e.gaxis.axis, v > 0);
            if (!name.empty()) m.captured(name, guid_);
        }
        return true;
    }
    case SDL_EVENT_MOUSE_MOTION:
    case SDL_EVENT_MOUSE_WHEEL:
        return false;                     /* the pointer goes on to the two buttons */
    default:
        return false;
    }
}

bool Input::event(const SDL_Event &e, Menu &m, float ww, float wh) {
    const Uint64 now = SDL_GetTicks();
    if (m.capture().active && capture(e, m, ww, wh)) return true;
    switch (e.type) {
    case SDL_EVENT_KEY_DOWN: {
        const struct { SDL_Keycode code; Key key; bool repeats; } keys[] = {
            {SDLK_UP, Key::Up, true}, {SDLK_DOWN, Key::Down, true}, {SDLK_LEFT, Key::Left, true}, {SDLK_RIGHT, Key::Right, true},
            {SDLK_W, Key::Up, true}, {SDLK_S, Key::Down, true}, {SDLK_A, Key::Left, true}, {SDLK_D, Key::Right, true},
            {SDLK_RETURN, Key::Accept, false}, {SDLK_KP_ENTER, Key::Accept, false}, {SDLK_SPACE, Key::Accept, false},
            {SDLK_ESCAPE, Key::Back, false}, {SDLK_BACKSPACE, Key::Back, false}, {SDLK_DELETE, Key::Clear, false},
            {SDLK_Q, Key::TabPrev, false}, {SDLK_E, Key::TabNext, false}, {SDLK_PAGEUP, Key::TabPrev, false},
            {SDLK_PAGEDOWN, Key::TabNext, false}};
        if (e.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)) return false;
        for (const auto &k : keys)
            if (k.code == e.key.key) {
                if (!e.key.repeat || k.repeats) m.key(k.key, Device::Keyboard);
                return true;
            }
        return false;
    }
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN: {
        used(e.gbutton.which);
        const struct { int button; Key key; } buttons[] = {
            {SDL_GAMEPAD_BUTTON_DPAD_UP, Key::Up}, {SDL_GAMEPAD_BUTTON_DPAD_DOWN, Key::Down}, {SDL_GAMEPAD_BUTTON_DPAD_LEFT, Key::Left},
            {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, Key::Right}, {SDL_GAMEPAD_BUTTON_SOUTH, Key::Accept}, {SDL_GAMEPAD_BUTTON_START, Key::Accept},
            {SDL_GAMEPAD_BUTTON_EAST, Key::Back}, {SDL_GAMEPAD_BUTTON_WEST, Key::Clear},
            {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, Key::TabPrev}, {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, Key::TabNext}};
        for (const auto &b : buttons)
            if (b.button == e.gbutton.button) {
                held_by_ = e.gbutton.which;
                press(m, b.key, now);
                return true;
            }
        return false;
    }
    case SDL_EVENT_GAMEPAD_BUTTON_UP:
        if (e.gbutton.which == held_by_ && e.gbutton.button >= SDL_GAMEPAD_BUTTON_DPAD_UP && e.gbutton.button <= SDL_GAMEPAD_BUTTON_DPAD_RIGHT) held_ = -1;
        return true;
    case SDL_EVENT_GAMEPAD_REMOVED:
        if (e.gdevice.which == held_by_) held_ = -1;
        return false;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
        const int a = e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX ? 0 : e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY ? 1 : -1;
        const int v = e.gaxis.value;
        const std::pair<SDL_JoystickID, int> axis{e.gaxis.which, e.gaxis.axis};
        if (std::abs(v) < RESTING) rested_[axis] = true;
        if (a < 0) return true;
        Stick *s = nullptr;
        for (Stick &x : sticks_) if (x.id == e.gaxis.which && x.axis == a) s = &x;
        if (!s) {
            sticks_.push_back({e.gaxis.which, a, 0});
            s = &sticks_.back();
        }
        /* A stick that hangs at its end from the start never moves the cursor: it has to have rested once. */
        if (std::abs(v) < RESTING) {
            if (held_ >= 0 && held_by_ == e.gaxis.which && s->at != 0) held_ = -1;
            s->at = 0;
        } else if (std::abs(v) > PUSHED && rested_[axis] && s->at == 0) {
            s->at = v > 0 ? 1.f : -1.f;
            held_by_ = e.gaxis.which;
            used(e.gaxis.which);
            press(m, a == 0 ? (v > 0 ? Key::Right : Key::Left) : (v > 0 ? Key::Down : Key::Up), now);
        }
        return true;
    }
    case SDL_EVENT_MOUSE_MOTION:
    case SDL_EVENT_MOUSE_BUTTON_DOWN: {
        const bool move = e.type == SDL_EVENT_MOUSE_MOTION;
        float x, y;
        to_menu(ww, wh, move ? e.motion.x : e.button.x, move ? e.motion.y : e.button.y, &x, &y);
        if (move) m.mouse_move(x, y);
        else if (e.button.button == SDL_BUTTON_LEFT) m.click(x, y);
        else if (e.button.button == SDL_BUTTON_RIGHT) m.right_click(x, y);
        else if (e.button.button == SDL_BUTTON_X1) m.key(Key::Back, Device::Mouse);
        return true;
    }
    case SDL_EVENT_MOUSE_WHEEL:
        if (e.wheel.y != 0) m.wheel(e.wheel.y > 0 ? 1 : -1);
        return true;
    default:
        return false;
    }
}

/* ---- picture */

bool Canvas::open() {
    ImGuiContext *before = ImGui::GetCurrentContext();
    context_ = ImGui::CreateContext();
    ImGui::SetCurrentContext(context_);
    ImGui::GetIO().IniFilename = nullptr;
    const bool ok = ImGui_ImplOpenGL3_Init("#version 330");
    if (!ok) {
        ImGui::DestroyContext(context_);
        context_ = nullptr;
    }
    ImGui::SetCurrentContext(before);
    scale_ = 0;
    return ok;
}

void Canvas::close() {
    if (!context_) return;
    ImGuiContext *before = ImGui::GetCurrentContext();
    ImGui::SetCurrentContext(context_);
    ImGui_ImplOpenGL3_Shutdown();
    ImGui::DestroyContext(context_);
    ImGui::SetCurrentContext(before == context_ ? nullptr : before);
    context_ = nullptr;
}

bool Canvas::draw(const Menu &m, const View &v) {
    if (v.w < 1 || v.h < 1) return true;
    if (!context_ && !open()) return false;
    ImGuiContext *before = ImGui::GetCurrentContext();
    ImGui::SetCurrentContext(context_);
    ImGuiIO &io = ImGui::GetIO();
    io.DisplaySize = {v.w, v.h};
    io.DeltaTime = 1 / 60.f;
    const float scale = scale_of(v.w, v.h);
    if (scale != scale_) {                      /* letters are drawn for exactly this size */
        ImGui_ImplOpenGL3_DestroyFontsTexture();
        io.Fonts->Clear();
        fonts_ = add_fonts(io.Fonts, scale);
        scale_ = scale;
        ImGui_ImplOpenGL3_CreateFontsTexture();
    }
    ImGui_ImplOpenGL3_NewFrame();
    ImGui::NewFrame();
    hm::draw(ImGui::GetForegroundDrawList(), fonts_, m, v);
    take_cut();
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    ImGui::SetCurrentContext(before);
    return true;
}

}
