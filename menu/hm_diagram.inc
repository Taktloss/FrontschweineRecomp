/* The overview of the controls, part of hm_draw.cpp: a gamepad or a keyboard and a mouse, drawn here, with what the
 * game does on each. Which of the two follows the device in use. */

const ImU32 HUES[] = {rgb(0x2fc52f), rgb(0xd8402a), rgb(0x3a86d8), rgb(0xe08a1a), rgb(0xa35fd0),
                      rgb(0x1fa8a0), rgb(0xd8c020), rgb(0x9c8420), rgb(0x8a8a8a), rgb(0xd8d8c0)};

std::string plain_input(std::string s) {
    for (char &c : s) c = (char)std::tolower((unsigned char)c);
    if (s == "enter") return "return";
    if (s == "esc") return "escape";
    if (s == "mouse1") return "lmb";
    if (s == "mouse2") return "mmb";
    if (s == "mouse3") return "rmb";
    return s;
}

std::vector<const Use *> uses_of(const std::vector<Use> &all, const std::string &input) {
    std::vector<const Use *> out;
    for (const Use &u : all)
        for (const std::string &in : u.inputs)
            if (plain_input(in) == plain_input(input)) {
                out.push_back(&u);
                break;
            }
    return out;
}

std::string names(const std::vector<const Use *> &uses) {
    std::string t;
    for (const Use *u : uses) t += (t.empty() ? "" : ", ") + u->what;
    return t;
}

/* A hog seen from above, with the ways it goes. */
void walking_figure(const Painter &q, float x, float y, bool tank) {
    const auto arrow = [&](float dx, float dy, float from, float to) {
        const float len = std::sqrt(dx * dx + dy * dy), ux = dx / len, uy = dy / len;
        q.line(x + ux * from, y + uy * from, x + ux * (to - 7), y + uy * (to - 7), HUES[0], 5);
        q.tri(x + ux * to, y + uy * to, x + ux * (to - 11) - uy * 8, y + uy * (to - 11) + ux * 8,
              x + ux * (to - 11) + uy * 8, y + uy * (to - 11) - ux * 8, HUES[0]);
    };
    arrow(0, -1, 24, 52);
    arrow(0, 1, 24, 52);
    if (tank) {
        for (int side : {-1, 1}) {                   /* turning: an arc on each side */
            ImVec2 pts[13];
            for (int i = 0; i < 13; i++) {
                const float a = -0.85f + i * (1.7f / 12);
                pts[i] = q.p(x + side * std::cos(a) * 40, y + std::sin(a) * 40);
            }
            q.d->AddPolyline(pts, 13, HUES[3], 0, 5 * q.s);
            const float ax = x + side * std::cos(0.85f) * 40, ay = y + std::sin(0.85f) * 40;
            q.tri(ax - side * 9, ay + 9, ax - side * 4, ay - 8, ax + side * 8, ay + 4, HUES[3]);
        }
    } else {
        arrow(-1, 0, 24, 52);
        arrow(1, 0, 24, 52);
        for (float dx : {-1.f, 1.f})
            for (float dy : {-1.f, 1.f}) arrow(dx, dy, 24, 44);
    }
    for (int side : {-1, 1}) q.tri(x + side * 6, y - 14, x + side * 19, y - 20, x + side * 16, y - 4, rgb(0xe39a86));
    q.dot(x, y, 18, LINE);
    q.dot(x, y, 16, rgb(0xe39a86));
    q.dot(x, y + 2, 11, OLIVE_HI);                   /* the helmet */
    q.d->AddEllipseFilled(q.p(x, y - 16), {8 * q.s, 6 * q.s}, rgb(0xf0b2a0));
}

void pad_body(const Painter &q, const View &v, float cx, float cy) {
    const auto shell = [&](float grow, ImU32 c) {
        for (float side : {-1.f, 1.f}) {
            q.dot(cx + side * 135, cy - 10, 82 + grow, c);
            q.line(cx + side * 150, cy, cx + side * 180, cy + 90, c, 92 + 2 * grow);
            q.dot(cx + side * 180, cy + 90, 46 + grow, c);
        }
        q.box(cx - 135 - grow, cy - 82 - grow, 270 + 2 * grow, 164 + 2 * grow, c, 20);
    };
    for (float side : {-1.f, 1.f}) {                 /* triggers and shoulder buttons */
        const float x = cx + side * 135;
        q.box(x - 42, cy - 152, 84, 34, LINE, 14);
        q.box(x - 39, cy - 149, 78, 30, BRASS, 12);
        q.box(x - 56, cy - 112, 112, 26, LINE, 12);
        q.box(x - 53, cy - 109, 106, 22, BRASS_HI, 10);
    }
    shell(5, LINE);
    shell(2, BRASS_HI);
    shell(-2, PLATE);

    const float dx = cx - 138, dy = cy - 18;
    q.box(dx - 14, dy - 40, 28, 80, LINE, 6);
    q.box(dx - 40, dy - 14, 80, 28, LINE, 6);
    q.box(dx - 11, dy - 37, 22, 74, PALE, 4);
    q.box(dx - 37, dy - 11, 74, 22, PALE, 4);
    const struct { const char *in; float x, y; } face[] = {{"y", 0, -34}, {"b", 34, 0}, {"a", 0, 34}, {"x", -34, 0}};
    for (const auto &b : face) {
        const float x = cx + 138 + b.x, y = cy - 18 + b.y;
        q.dot(x, y, 19, LINE);
        q.dot(x, y, 16, PALE);
        if (v.pad == Pad::PlayStation) symbol(q, b.in, x, y, 6.5f, LINE);
        else q.text(q.f.small, x, y - 1, LINE, input_label(b.in, true, v.pad), 30, .5f);
    }
    for (float side : {-1.f, 1.f}) {
        q.box(cx + side * 38 - 17, cy - 48, 34, 18, LINE, 9);
        q.box(cx + side * 38 - 14, cy - 45, 28, 12, PALE, 6);
        q.dot(cx + side * 62, cy + 46, 36, LINE);
        q.dot(cx + side * 62, cy + 46, 31, SLOT);
        q.dot(cx + side * 62, cy + 46, 21, BRASS);
    }
}

void pad_diagram(const Painter &q, const View &v, const Menu &m) {
    const float cx = 640, cy = 388;
    pad_body(q, v, cx, cy);

    /* every place of the pad and the names of the inputs that sit there, in the order of the labels */
    struct Spot { const char *name; std::vector<std::string> inputs; float x, y; bool left; float lowest; };
    const Spot spots[] = {
        {"lefttrigger", {"lefttrigger", "lefttrigger+"}, cx - 135, cy - 136, true},
        {"leftshoulder", {"leftshoulder"}, cx - 135, cy - 98, true},
        {"back", {"back"}, cx - 38, cy - 39, true},
        {"dpad", {"dpup", "dpdown", "dpleft", "dpright"}, cx - 170, cy - 18, true, 384},
        {"lstick", {"leftx-", "leftx+", "lefty-", "lefty+", "leftstick"}, cx - 62, cy + 46, true, 476},
        {"righttrigger", {"righttrigger", "righttrigger+"}, cx + 135, cy - 136, false},
        {"rightshoulder", {"rightshoulder"}, cx + 135, cy - 98, false},
        {"start", {"start"}, cx + 38, cy - 39, false},
        {"y", {"y"}, cx + 148, cy - 62, false},
        {"b", {"b"}, cx + 182, cy - 18, false},
        {"x", {"x"}, cx + 104, cy - 8, false},
        {"a", {"a"}, cx + 138, cy + 26, false},
        {"rstick", {"rightstick_move", "rightstick"}, cx + 62, cy + 46, false},
    };
    float ly = 236, ry = 222;
    for (const Spot &spot : spots) {
        std::vector<const Use *> uses;
        for (const std::string &in : spot.inputs)
            for (const Use *u : uses_of(m.screen().pad, in))
                if (std::find(uses.begin(), uses.end(), u) == uses.end()) uses.push_back(u);
        if (uses.empty()) continue;
        const std::string at = spot.name;
        const std::string name = at == "dpad" ? std::string(language() == Lang::De ? "Kreuz" : "D-pad")
                               : at == "lstick" ? std::string("L-Stick") : at == "rstick" ? std::string(T(Text::RightStickName))
                               : at == "start" ? std::string("Start")
                               : at == "back" ? std::string(v.pad == Pad::PlayStation ? "Share" : "Select")
                               : input_label(at, true, v.pad);
        float &y = spot.left ? ly : ry;
        y = std::max(y, spot.lowest);
        const ImU32 hue = HUES[uses[0]->hue];
        const float x = spot.left ? 58.f : 912.f, w = 310;
        const float edge = spot.left ? x + w : x;
        q.line(edge, y, edge + (spot.left ? 16 : -16), y, hue, 3);
        if (at == "start") {                         /* over the face buttons, not through them */
            q.line(edge - 16, y, cx + 100, cy - 80, hue, 3);
            q.line(cx + 100, cy - 80, spot.x, spot.y, hue, 3);
        } else {
            q.line(edge + (spot.left ? 16 : -16), y, spot.x, spot.y, hue, 3);
        }
        q.dot(spot.x, spot.y, 5, hue);
        q.box(x, y - 16, w, 32, LINE, 10);
        q.box(x + 2, y - 14, w - 4, 28, SLOT, 8);
        q.box(x + (spot.left ? w - 10 : 3), y - 12, 7, 24, hue, 3);
        const bool drawn = v.pad == Pad::PlayStation && (at == "a" || at == "b" || at == "x" || at == "y");
        if (drawn) symbol(q, at, x + 24, y, 6.5f, PALE);
        const float nw = drawn ? 22 : q.width(q.f.small, name);
        if (!drawn) q.text(q.f.small, x + 14, y - 1, MUTED, name, 110);
        q.text(q.f.small, x + 14 + nw + 12, y - 1, PALE, names(uses), w - nw - 40);
        y += spot.left ? 46 : 40;
    }
    q.text(q.f.small, 1218, 600, MUTED,
           fill(T(Text::FnMenu), (v.pad == Pad::PlayStation ? std::string("Share") : std::string("Select")) + " + L3"), 420, 1);
}

void key_diagram(const Painter &q, const View &v, const Menu &m) {
    struct Cap { const char *name, *label; float width; };
    static const std::vector<std::vector<Cap>> rows = {
        {{"Escape", "Esc", 1.5f}, {"F1", "F1", 1.125f}, {"F2", "F2", 1.125f}, {"F3", "F3", 1.125f}, {"F4", "F4", 1.125f}, {"F5", "F5", 1.125f}, {"F6", "F6", 1.125f}, {"F7", "F7", 1.125f}, {"F8", "F8", 1.125f}, {"F9", "F9", 1.125f}, {"F10", "F10", 1.125f}, {"F11", "F11", 1.125f}, {"F12", "F12", 1.125f}},
        {{"`", nullptr, 1}, {"1", nullptr, 1}, {"2", nullptr, 1}, {"3", nullptr, 1}, {"4", nullptr, 1}, {"5", nullptr, 1}, {"6", nullptr, 1}, {"7", nullptr, 1}, {"8", nullptr, 1}, {"9", nullptr, 1}, {"0", nullptr, 1}, {"-", nullptr, 1}, {"=", nullptr, 1}, {"Backspace", "", 2}},
        {{"Tab", "Tab", 1.5f}, {"Q", nullptr, 1}, {"W", nullptr, 1}, {"E", nullptr, 1}, {"R", nullptr, 1}, {"T", nullptr, 1}, {"Y", nullptr, 1}, {"U", nullptr, 1}, {"I", nullptr, 1}, {"O", nullptr, 1}, {"P", nullptr, 1}, {"[", nullptr, 1}, {"]", nullptr, 1}, {"Return", "Enter", 1.5f}},
        {{"CapsLock", "", 1.75f}, {"A", nullptr, 1}, {"S", nullptr, 1}, {"D", nullptr, 1}, {"F", nullptr, 1}, {"G", nullptr, 1}, {"H", nullptr, 1}, {"J", nullptr, 1}, {"K", nullptr, 1}, {"L", nullptr, 1}, {";", nullptr, 1}, {"'", nullptr, 1}, {"\\", nullptr, 1}},
        {{"Left Shift", "Shift", 2.25f}, {"Z", nullptr, 1}, {"X", nullptr, 1}, {"C", nullptr, 1}, {"V", nullptr, 1}, {"B", nullptr, 1}, {"N", nullptr, 1}, {"M", nullptr, 1}, {",", nullptr, 1}, {".", nullptr, 1}, {"/", nullptr, 1}, {"Right Shift", "Shift", 2.75f}},
        {{"Left Ctrl", "Strg", 1.75f}, {"Left Alt", "Alt", 1.5f}, {"Space", "", 8}, {"Right Alt", "Alt", 1.5f}, {"Right Ctrl", "Strg", 1.75f}},
    };
    const std::vector<Use> &keys = m.screen().keys;
    const auto cap = [&](const char *name, const char *label, float x, float y, float w) {
        std::vector<const Use *> uses = uses_of(keys, name);
        const bool menu = std::string(name) == "F10";
        const ImU32 face = !uses.empty() ? HUES[uses[0]->hue] : menu ? BRASS_HI : rgb(0x2c3312);
        q.box(x, y, w - 3, 41, LINE, 6);
        q.box(x + 2, y + 2, w - 7, 36, face, 5);
        const std::string n = name;
        if (n == "Up" || n == "Down" || n == "Left" || n == "Right" || n == "Backspace") {
            const float dx = n == "Left" || n == "Backspace" ? -1.f : n == "Right" ? 1.f : 0.f, dy = n == "Up" ? -1.f : n == "Down" ? 1.f : 0.f;
            const float ox = x + (w - 3) / 2, oy = y + 19;
            const ImU32 c = uses.empty() ? DIM : rgb(0xffffff);
            q.line(ox - dx * 9, oy - dy * 9, ox + dx * 2, oy + dy * 2, c, 4);
            q.tri(ox + dx * 10, oy + dy * 10, ox - dy * 7, oy + dx * 7, ox + dy * 7, oy - dx * 7, c);
            return;
        }
        const std::string t = label ? std::string(label) : v.key_name ? v.key_name(name) : n;
        q.text(q.f.small, x + (w - 3) / 2, y + 19, !uses.empty() || menu ? rgb(0xffffff) : DIM, t, w - 8, .5f, uses.empty() ? 0 : 1.5f);
    };
    const float u = 44, left = 58, top = 208;
    for (size_t r = 0; r < rows.size(); r++) {
        float x = left;
        for (const Cap &c : rows[r]) {
            cap(c.name, c.label, x, top + r * u, c.width * u);
            x += c.width * u;
        }
    }
    const float ax = left + 15 * u + 14;
    cap("Up", "", ax + u, top + 4 * u, u);
    cap("Left", "", ax, top + 5 * u, u);
    cap("Down", "", ax + u, top + 5 * u, u);
    cap("Right", "", ax + 2 * u, top + 5 * u, u);

    /* the mouse */
    const float mx = 1060, my = 210;
    q.box(mx - 66, my - 2, 132, 184, LINE, 62);
    q.box(mx - 62, my + 2, 124, 176, PLATE, 58);
    const struct { const char *in; float x; } buttons[] = {{"LMB", -54}, {"RMB", 4}};
    for (const auto &b : buttons) {
        const auto uses = uses_of(keys, b.in);
        q.box(mx + b.x, my + 14, 50, 62, LINE, 18);
        q.box(mx + b.x + 3, my + 17, 44, 56, uses.empty() ? PLATE_HI : HUES[uses[0]->hue], 16);
    }
    const auto middle = uses_of(keys, "MMB");
    q.box(mx - 8, my + 22, 16, 40, LINE, 8);
    q.box(mx - 5, my + 25, 10, 34, middle.empty() ? PALE : HUES[middle[0]->hue], 5);
    float y = my + 204;
    const struct { const char *in; Text name; } said[] = {{"LMB", Text::MouseLeft}, {"RMB", Text::MouseRight}, {"MMB", Text::MouseMiddle}, {"mousemove", Text::MouseMoveName}};
    for (const auto &s : said) {
        const auto uses = uses_of(keys, s.in);
        if (uses.empty()) continue;
        q.box(mx - 140, y - 9, 12, 18, HUES[uses[0]->hue], 4);
        q.text(q.f.small, mx - 120, y - 1, PALE, std::string(T(s.name)) + ": " + names(uses), 280);
        y += 26;
    }

    /* all of it once more in words */
    struct Line { ImU32 hue; std::string what, on; };
    std::vector<Line> said_keys;
    for (const Use &use : keys) {
        std::vector<std::string> in = use.inputs;
        const auto has = [&](const char *n) { return std::find(in.begin(), in.end(), n) != in.end(); };
        std::string on;
        const bool arrows = has("Up") && has("Down") && has("Left") && has("Right");
        if (arrows)
            for (const char *n : {"Up", "Down", "Left", "Right"}) in.erase(std::find(in.begin(), in.end(), n));
        const bool letters = use.hue == 0 && in.size() == 4;
        for (const std::string &i : in) {
            const std::string name = i == "mousemove" ? std::string(T(Text::MouseMoveName)) : input_label(i, false, v.pad, v.key_name);
            on += (on.empty() ? "" : letters ? " " : ", ") + name;
        }
        if (arrows) on += (on.empty() ? "" : ", ") + std::string(T(Text::ArrowKeys));
        said_keys.push_back({HUES[use.hue], use.what, on});
    }
    said_keys.push_back({BRASS_HI, fill(T(Text::FnMenu), "F10"), ""});
    for (size_t i = 0; i < said_keys.size(); i++) {
        const Line &l = said_keys[i];
        const float x = i < 6 ? 58.f : 468.f, ly = 488 + 24.f * (i % 6);
        q.box(x, ly - 9, 12, 18, l.hue, 4);
        const std::string what = l.what + (l.on.empty() ? "" : ":");
        q.text(q.f.small, x + 20, ly - 1, MUTED, what, 390);
        const float w = q.width(q.f.small, what) + 8;
        if (!l.on.empty()) q.text(q.f.small, x + 20 + w, ly - 1, PALE, l.on, 380 - w);
    }
}

void diagram(const Painter &q, const View &v, const Menu &m) {
    const Screen &s = m.screen();
    nameplate(q, 440, 40, 400, 40, s.title, q.f.title);
    q.plate(40, 196, 1200, 432, 22, OLIVE_LO, OLIVE, rgb(0x3a3603), false);
    for (const Hit &h : m.hits()) line_row(q, v, m, h);
    const bool pad = m.device() == Device::Gamepad;
    if (pad) pad_diagram(q, v, m);
    else key_diagram(q, v, m);
    const float fx = pad ? 122 : 940, fy = 560;
    walking_figure(q, fx, fy, s.tank);
    q.wrapped(q.f.small, fx + 70, fy - 26, HELP, T(s.tank ? Text::FigureTank : Text::FigureModern), pad ? 220 : 220, 3);
    q.text(q.f.small, 640, 650, HELP, m.help(), 1150, .5f);
}
