#include "hm_ini.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace hm {
namespace {

std::string bare(const std::string &s) {
    const size_t from = s.find_first_not_of(" \t\r"), to = s.find_last_not_of(" \t\r");
    return from == s.npos ? std::string() : s.substr(from, to - from + 1);
}

}

Ini::Ini(const std::string &text) {
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        lines_.push_back(line);
    }
}

Ini Ini::load(const std::string &path) {
    std::ifstream in(std::filesystem::u8path(path), std::ios::binary);
    std::ostringstream all;
    all << in.rdbuf();
    return Ini(all.str());
}

/* Written beside it and moved over it: a full disk must not leave half a file. */
bool Ini::save(const std::string &path) const {
    const std::filesystem::path to = std::filesystem::u8path(path), beside = std::filesystem::u8path(path + ".new");
    {
        std::ofstream out(beside, std::ios::trunc | std::ios::binary);
        out << text();
        if (!out.flush()) {
            std::fprintf(stderr, "menu: cannot write %s\n", path.c_str());
            return false;
        }
    }
    std::error_code ec;
    std::filesystem::rename(beside, to, ec);
    if (ec) std::fprintf(stderr, "menu: cannot write %s: %s\n", path.c_str(), ec.message().c_str());
    return !ec;
}

std::string Ini::text() const {
    std::string out;
    for (const std::string &l : lines_) out += l + "\n";
    return out;
}

/* The line of the key, else -1. end: behind the last line of the section that says something, -1 without it. */
int Ini::find(const std::string &section, const std::string &key, int *end) const {
    std::string now;
    bool in = section.empty();
    if (end) *end = in ? 0 : -1;
    for (int i = 0; i < (int)lines_.size(); i++) {
        const std::string l = bare(lines_[i]);
        if (l.empty()) continue;
        if (l.front() == '[') {
            const size_t close = l.find(']');
            now = l.substr(1, close == l.npos ? l.npos : close - 1);
            in = now == section;
            if (in && end) *end = i + 1;
            continue;
        }
        if (!in) continue;
        if (end) *end = i + 1;
        if (l.front() == '#' || l.front() == ';') continue;
        const size_t eq = l.find('=');
        if (eq != l.npos && bare(l.substr(0, eq)) == key) return i;
    }
    return -1;
}

bool Ini::has(const std::string &section) const {
    int end = -1;
    find(section, "", &end);
    return end >= 0;
}

bool Ini::has(const std::string &section, const std::string &key) const { return find(section, key, nullptr) >= 0; }

std::string Ini::get(const std::string &section, const std::string &key) const {
    const int i = find(section, key, nullptr);
    return i < 0 ? "" : bare(lines_[i].substr(lines_[i].find('=') + 1));
}

void Ini::set(const std::string &section, const std::string &key, const std::string &value) {
    int end = -1;
    const int i = find(section, key, &end);
    if (i >= 0) {
        const size_t eq = lines_[i].find('=');
        lines_[i] = lines_[i].substr(0, eq + 1) + " " + value;
        return;
    }
    if (end < 0) {
        if (!lines_.empty()) lines_.push_back("");
        lines_.push_back("[" + section + "]");
        end = (int)lines_.size();
    }
    lines_.insert(lines_.begin() + end, key + " = " + value);
}

}
