/* First start of the AppImage: pick the disc and the folder, watch the game being built, then play.
 *
 * setup <AppImage folder>   ends with 10 when the game is to be started now, else with 0.
 * The work is done by install.py beside this program, which answers in lines of tab separated words. */
#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "hm_common.h"

using namespace hm;
namespace fs = std::filesystem;

namespace {

std::string env(const char *name) {
    const char *v = std::getenv(name);
    return v ? v : "";
}

std::string first_line(const fs::path &file) {
    std::ifstream in(file);
    std::string line;
    std::getline(in, line);
    return line;
}

std::string xdg(const char *name, const char *otherwise) {
    const std::string v = env(name);
    return v.empty() ? env("HOME") + otherwise : v;
}

std::vector<std::string> words(const std::string &line) {
    std::vector<std::string> out{""};
    for (char c : line)
        if (c == '\t') out.emplace_back();
        else out.back() += c;
    return out;
}

std::string free_space(fs::path dir) {
    std::error_code ec;
    while (!dir.empty() && !fs::exists(dir, ec) && dir != dir.parent_path()) dir = dir.parent_path();
    const auto space = fs::space(dir, ec);
    if (ec) return "?";
    char text[32];
    std::snprintf(text, sizeof text, "%.1f GB", space.available / 1e9);
    return text;
}

/* A child whose lines are read without waiting for them. */
struct Child {
    SDL_Process *process = nullptr;
    SDL_IOStream *out = nullptr;
    std::string part;

    bool start(const std::vector<std::string> &args) {
        std::vector<const char *> argv;
        for (const auto &a : args) argv.push_back(a.c_str());
        argv.push_back(nullptr);
        process = SDL_CreateProcess(argv.data(), true);
        out = process ? SDL_GetProcessOutput(process) : nullptr;
        return out != nullptr;
    }
    /* false: ended, every line has been read */
    bool poll(std::vector<std::string> &lines, int &code) {
        char buf[4096];
        size_t n;
        while ((n = SDL_ReadIO(out, buf, sizeof buf)) > 0)
            for (size_t i = 0; i < n; i++)
                if (buf[i] == '\n') { lines.push_back(part); part.clear(); }
                else part += buf[i];
        if (SDL_GetIOStatus(out) == SDL_IO_STATUS_NOT_READY) return true;
        if (!SDL_WaitProcess(process, true, &code)) return true;
        close();
        return false;
    }
    void stop() {
        if (!process) return;
        SDL_KillProcess(process, false);         /* install.py takes its own children with it */
        SDL_WaitProcess(process, true, nullptr);
        close();
    }
    void close() {
        SDL_DestroyProcess(process);
        process = nullptr;
        out = nullptr;
        part.clear();
    }
};

const char *const kStages[] = {"Werkzeuge laden", "Werkzeuge entpacken", "Spielcode erzeugen", "Spiel übersetzen", "Fertigstellen"};
const float kShare[] = {0.25f, 0.12f, 0.18f, 0.43f, 0.02f};

class Setup : public Source {
public:
    explicit Setup(const std::string &app) : app_(app) {
        config_ = fs::path(xdg("XDG_CONFIG_HOME", "/.config")) / "frontschweine";
        dir_ = first_line(config_ / "ort");
        if (dir_.empty()) dir_ = xdg("XDG_DATA_HOME", "/.local/share") + "/frontschweine";
        version_ = first_line(app_ + "/stand");
        look_at_folder();
    }

    bool quit = false, play = false;

    Screen screen(const std::string &id, const std::string &) override {
        Screen s;
        s.id = id;
        if (id == "progress") progress_screen(s);
        else if (id == "error") error_screen(s);
        else if (id.rfind("disc:", 0) == 0) files(s, id.substr(5), false);
        else if (id.rfind("ziel:", 0) == 0) files(s, id.substr(5), true);
        else start_screen(s);
        return s;
    }

    void change(Menu &, const std::string &, const std::string &, int) override {}
    void bind(const std::string &, const std::string &, int, const std::string &, const std::string &) override {}
    void leave(Menu &) override {}

    void accept(Menu &m, const std::string &screen, const std::string &row) override {
        if (row == "quit") quit = true;
        else if (row == "play") play = true;
        else if (row == "disc") { note_.clear(); m.open("disc:"); }
        else if (row == "folder") { note_.clear(); m.open("ziel:"); }
        else if (row == "install" || row == "retry") begin(m);
        else if (row == "again") { m.reset(); m.open("disc:"); }
        else if (row == "cancel") { child_.stop(); running_ = false; m.reset(); note_ = "Abgebrochen. Beim nächsten Mal geht es dort weiter, wo schon etwas fertig ist."; }
        else if (row == "take") {
            fs::path chosen = screen.substr(5);
            std::error_code ec;
            if (chosen.filename() != "frontschweine" && chosen.filename() != "Frontschweine" && !fs::exists(chosen / "stand", ec)) chosen /= "Frontschweine";
            dir_ = chosen.string();
            look_at_folder();
            m.reset();
        } else if (row.rfind("go:", 0) == 0) {
            const std::string to = row.substr(3);
            std::error_code ec;
            if (fs::is_directory(to, ec)) m.open(screen.substr(0, 5) + to);
            else choose_disc(m, to);
        }
    }

    /* once a picture, while install.py runs */
    bool tick() {
        if (!running_) return false;
        std::vector<std::string> lines;
        int code = 0;
        const bool alive = child_.poll(lines, code);
        for (const auto &line : lines) {
            const auto w = words(line);
            if (w[0] == "P" && w.size() > 3) {
                stage_ = std::clamp(std::atoi(w[1].c_str()), 0, 4);
                fraction_ = (float)std::atof(w[2].c_str());
                detail_ = w[3];
            } else if (w[0] == "E" && w.size() > 1) {
                error_ = w[1];
            } else if (w[0] == "F") {
                done_ = true;
            }
        }
        if (!alive) {
            running_ = false;
            if (!done_ && error_.empty()) error_ = "Die Einrichtung ist unerwartet abgebrochen.";
            ended_ = true;
        }
        return !lines.empty() || !alive;
    }
    bool take_end() { const bool e = ended_; ended_ = false; return e; }
    bool done() const { return done_; }
    bool running() const { return running_; }
    void stop() { child_.stop(); }

private:
    std::string python() const { return app_ + "/python/bin/python3"; }

    void look_at_folder() {
        std::error_code ec;
        installed_ = first_line(fs::path(dir_) / "stand");
        done_ = !version_.empty() && installed_ == version_ && fs::exists(fs::path(dir_) / "Frontschweine_Recompiled", ec);
        const fs::path kept = fs::path(dir_) / "quelle/disc/Frontschweine (Germany).cue";
        if (cue_.empty() && fs::exists(kept, ec) && !installed_.empty()) cue_ = kept.string();
        if (!cue_.empty() && !fs::exists(cue_, ec)) cue_.clear();
        done_ = done_ && fs::exists(kept, ec);
    }

    void start_screen(Screen &s) {
        s.start = true;
        s.note = note_;
        const bool update = !installed_.empty() && !done_;
        const std::string name = cue_.empty() ? "noch nicht gewählt" : cue_.rfind(dir_ + "/", 0) == 0 ? "aus der Installation" : fs::path(cue_).filename().string();
        if (done_) {
            s.rows.push_back({"play", "Spielen", "", "Das Spiel ist fertig. Künftig startet das AppImage es gleich."});
        } else {
            Row go{"install", update ? "Aktualisieren" : "Installieren", "", update ? "Baut die neue Fassung. Einstellungen und Spielstände bleiben."
                   : "Baut das Spiel aus deiner Disc. Lädt einmalig Werkzeuge (833 MB) und braucht etwa 6 GB Platz."};
            go.enabled = !cue_.empty();
            s.rows.push_back(go);
            s.rows.push_back({"disc", "Disc wählen", "", cue_.empty() ? "Deine deutsche Disc (SLES-02767) als .cue mit .bin-Dateien." : "Gewählt: " + name});
            s.rows.push_back({"folder", "Spielordner", "", "Installiert nach " + dir_ + " (" + free_space(dir_) + " frei)"});
        }
        s.rows.push_back({"quit", "Beenden", "", ""});
        s.status = "Disc: " + name + "  ·  " + free_space(dir_) + " frei";
    }

    void progress_screen(Screen &s) {
        s.title = "Einrichtung";
        float all = 0;
        for (int i = 0; i < 5; i++) {
            Row r{"stage" + std::to_string(i), kStages[i], "", ""};
            r.kind = Kind::Info;
            if (i < stage_) { r.value = "fertig"; all += kShare[i]; }
            else if (i == stage_) { r.value = std::to_string((int)(fraction_ * 100)) + " %"; all += kShare[i] * fraction_; }
            s.rows.push_back(r);
        }
        Row c{"cancel", "Abbrechen", "", ""};
        c.confirm = "Wirklich abbrechen? Noch einmal drücken.";
        s.rows.push_back(c);
        s.progress = all;
        s.note = detail_;
        s.status = std::to_string((int)(all * 100)) + " %  ·  das dauert eine Weile";
    }

    void error_screen(Screen &s) {
        s.title = "Fehler";
        s.note = error_;
        const std::string log = dir_ + "/installation.log";
        s.rows.push_back({"retry", "Noch einmal", "", ""});
        s.rows.push_back({"again", "Andere Disc wählen", "", ""});
        s.rows.push_back({"quit", "Beenden", "", ""});
        Row r{"log", "Protokoll:", "", ""};
        r.kind = Kind::Info;
        s.rows.push_back(r);
        r.id = "logpath";
        r.label = log;
        s.rows.push_back(r);
        s.status = log;
    }

    void files(Screen &s, const std::string &folder, bool for_folder) {
        s.title = for_folder ? "Spielordner wählen" : "Disc wählen";
        s.note = note_;
        std::error_code ec;
        const std::string pre = "go:";
        const auto add = [&](const fs::path &p, const std::string &label, const std::string &help) {
            s.rows.push_back({pre + p.string(), label, "", help});
        };
        if (folder.empty()) {
            const std::string home = env("HOME");
            add(home, "Persönlicher Ordner", home);
            if (!for_folder && fs::is_directory(home + "/Downloads", ec)) add(home + "/Downloads", "Downloads", home + "/Downloads");
            /* SD cards and sticks: /run/media/<user>/<name> on most systems, /run/media/<name> on some Decks */
            for (const std::string base : {std::string("/run/media"), "/run/media/" + env("USER"), std::string("/media"), "/media/" + env("USER"), std::string("/mnt")})
                for (const auto &p : folders(base, false))
                    if (p.filename() != env("USER")) add(p, "Laufwerk " + p.filename().string(), p.string());
            add("/", "Ganzes System", "/");
            s.status = "Ort wählen";
            return;
        }
        if (for_folder) s.rows.push_back({"take", "Diesen Ordner nehmen", "", folder + " (" + free_space(folder) + " frei)"});
        if (folder != "/") add(fs::path(folder).parent_path(), "Übergeordneter Ordner", "");
        for (const auto &p : folders(folder, false)) add(p, p.filename().string() + "/", "");
        if (!for_folder)
            for (const auto &p : folders(folder, true)) add(p, p.filename().string(), "");
        s.status = for_folder ? folder + "  ·  " + free_space(folder) + " frei" : folder;
    }

    /* the folders in one, or the disc images */
    static std::vector<fs::path> folders(const fs::path &in, bool images) {
        std::vector<fs::path> out;
        std::error_code ec;
        for (fs::directory_iterator i(in, fs::directory_options::skip_permission_denied, ec), end; !ec && i != end; i.increment(ec)) {
            const std::string name = i->path().filename().string();
            if (name.empty() || name[0] == '.') continue;
            std::error_code e2;
            if (!images) {
                if (i->is_directory(e2)) out.push_back(i->path());
                continue;
            }
            std::string x = i->path().extension().string();
            for (char &c : x) c = (char)std::tolower((unsigned char)c);
            if (x == ".cue" || x == ".bin" || x == ".iso" || x == ".chd" || x == ".img") out.push_back(i->path());
        }
        std::sort(out.begin(), out.end());
        return out;
    }

    void choose_disc(Menu &m, const std::string &path) {
        Child check;
        std::vector<std::string> lines;
        int code = 0;
        if (check.start({python(), app_ + "/install.py", "check", path}))
            while (check.poll(lines, code)) SDL_Delay(20);
        const auto w = words(lines.empty() ? "" : lines.back());
        if (w[0] == "OK" && w.size() > 1) {
            cue_ = w[1];
            note_.clear();
            m.reset();
            m.stand("install");
        } else {
            note_ = w.size() > 1 ? w[1] : "Die Disc ließ sich nicht prüfen.";
        }
    }

    void begin(Menu &m) {
        std::error_code ec;
        fs::create_directories(config_, ec);
        std::ofstream(config_ / "ort") << dir_ << '\n';
        error_.clear();
        note_.clear();
        detail_.clear();
        stage_ = 0;
        fraction_ = 0;
        done_ = false;
        m.reset();
        if (!child_.start({python(), app_ + "/install.py", "run", app_, dir_, cue_})) {
            error_ = std::string("Start fehlgeschlagen: ") + SDL_GetError();
            m.open("error");
            return;
        }
        running_ = true;
        m.open("progress");
    }

    std::string app_, dir_, cue_, version_, installed_, note_, error_, detail_;
    fs::path config_;
    Child child_;
    int stage_ = 0;
    float fraction_ = 0;
    bool running_ = false, done_ = false, ended_ = false;
};

}

int main(int argc, char **argv) {
    if (argc < 2) return 1;
    set_language(Lang::De);
    SDL_SetAppMetadata("Frontschweine", nullptr, "frontschweine");
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "0");
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        std::fprintf(stderr, "setup: %s\n", SDL_GetError());
        return 1;
    }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    const bool deck = env("SteamDeck") == "1" || env("XDG_CURRENT_DESKTOP") == "gamescope";
    SDL_Window *window = SDL_CreateWindow("Frontschweine einrichten", 1280, 800,
                                          SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | (deck ? SDL_WINDOW_FULLSCREEN : 0));
    if (!window || !SDL_GL_CreateContext(window)) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Frontschweine", SDL_GetError(), nullptr);
        return 1;
    }
    SDL_GL_SetSwapInterval(1);

    Setup setup(argv[1]);
    Menu menu(setup, "start");
    Input input;
    Canvas canvas;
    const Uint64 began = SDL_GetTicks();

    while (!setup.quit && !setup.play) {
        int ww = 0, wh = 0, pw = 0, ph = 0;
        SDL_GetWindowSize(window, &ww, &wh);
        SDL_GetWindowSizeInPixels(window, &pw, &ph);
        SDL_Event e;
        if (SDL_WaitEventTimeout(&e, 16)) do {
            if (e.type == SDL_EVENT_QUIT) setup.quit = true;
            else if (e.type == SDL_EVENT_GAMEPAD_ADDED) SDL_OpenGamepad(e.gdevice.which);
            else input.event(e, menu, (float)ww, (float)wh);
        } while (SDL_PollEvent(&e));
        input.tick(menu, SDL_GetTicks());

        if (setup.tick()) menu.refresh();
        if (setup.take_end()) {
            menu.reset();
            if (setup.done()) menu.stand("play");
            else menu.open("error");
        }

        View v;
        v.w = (float)pw;
        v.h = (float)ph;
        v.time = (SDL_GetTicks() - began) / 1000.0;
        v.pad = input.pad();
        v.version = "Einrichtung";
        glViewport(0, 0, pw, ph);
        glClearColor(0.08f, 0.05f, 0.02f, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        canvas.draw(menu, v);
        SDL_GL_SwapWindow(window);
        /* without a graphics card the pace is not held by the swap */
        if (setup.running()) SDL_Delay(30);
    }
    setup.stop();
    canvas.close();
    SDL_Quit();
    return setup.play ? 10 : 0;
}
