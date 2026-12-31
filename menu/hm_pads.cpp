#include "hm_pads.h"

#include <algorithm>

#include "hm_ini.h"

namespace hm {

std::string pad_key(const std::vector<PadInfo> &pads, size_t index) {
    int n = 1;
    for (size_t i = 0; i < index; i++) n += pads[i].guid == pads[index].guid;
    return pads[index].guid + "#" + std::to_string(n);
}

std::string pad_label(const std::vector<PadInfo> &pads, size_t index) {
    constexpr size_t LONGEST = 28;      /* bytes; a name is cut between two letters */
    std::string name = pads[index].name;
    if (name.size() > LONGEST) {
        size_t cut = LONGEST;
        while (cut && ((unsigned char)name[cut] & 0xC0) == 0x80) cut--;
        while (cut && name[cut - 1] == ' ') cut--;
        name = name.substr(0, cut) + "…";
    }
    int n = 1, of = 0;
    for (size_t i = 0; i < pads.size(); i++)
        if (pads[i].name == pads[index].name) {
            of++;
            n += i < index;
        }
    return of > 1 ? name + " (" + std::to_string(n) + ")" : name;
}

void place_pads(std::vector<PadInfo> &places, const std::vector<PadInfo> &now) {
    for (PadInfo &p : places)
        if (p.id && std::none_of(now.begin(), now.end(), [&](const PadInfo &n) { return n.id == p.id; })) p.id = 0;
    for (const PadInfo &n : now) {
        if (std::any_of(places.begin(), places.end(), [&](const PadInfo &p) { return p.id == n.id; })) continue;
        const auto empty = std::find_if(places.begin(), places.end(), [&](const PadInfo &p) { return !p.id && p.guid == n.guid; });
        if (empty != places.end()) *empty = n;
        else places.push_back(n);
    }
}

size_t pads_present(const std::vector<PadInfo> &pads) {
    return (size_t)std::count_if(pads.begin(), pads.end(), [](const PadInfo &p) { return p.id != 0; });
}

PadSettings load_pad_settings(const std::string &file) {
    const Ini ini = Ini::load(file);
    PadSettings s;
    s.strict = ini.get("", "turns") == "player";
    for (int i = 0; i < kPlayers; i++) s.player[i] = ini.get("", "player" + std::to_string(i + 1));
    return s;
}

void save_pad_settings(const std::string &file, const PadSettings &s) {
    Ini ini = Ini::load(file);
    ini.set("", "turns", s.strict ? "player" : "all");
    for (int i = 0; i < kPlayers; i++) ini.set("", "player" + std::to_string(i + 1), s.player[i].empty() ? "auto" : s.player[i]);
    ini.save(file);
}

static bool automatic(const std::string &v) { return v.empty() || v == "auto"; }

std::vector<int> assign_pads(const std::vector<PadInfo> &pads, const PadSettings &s) {
    std::vector<int> of(kPlayers, -1);
    std::vector<bool> taken(pads.size(), false);
    for (int p = 0; p < kPlayers; p++)
        for (size_t i = 0; i < pads.size(); i++)
            if (s.player[p] == pad_key(pads, i)) {
                of[p] = (int)i;
                taken[i] = true;
            }
    for (int p = 0; p < kPlayers; p++) {
        if (!automatic(s.player[p])) continue;
        const auto free = std::find(taken.begin(), taken.end(), false);
        if (free == taken.end()) break;
        of[p] = (int)(free - taken.begin());
        *free = true;
    }
    return of;
}

std::vector<uint32_t> route_pads(const std::vector<PadInfo> &pads, const PadSettings &s, int humans, int turn) {
    std::vector<uint32_t> out;
    if (pads_present(pads) < 2) return out;
    if (s.strict && humans > 1 && turn >= 0 && turn < kPlayers) {
        const int i = assign_pads(pads, s)[turn];
        if (i >= 0 && pads[i].id) return {pads[i].id};
    }
    for (const PadInfo &p : pads)
        if (p.id) out.push_back(p.id);
    return out;
}

}
