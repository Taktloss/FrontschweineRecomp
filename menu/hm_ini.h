/* The ini files the runtime reads its inputs from, keybinds.ini and input.ini, and the menu's own menu.ini. Only
 * the lines that change are written anew; comments and everything unknown stay as the player has them. */
#ifndef HM_INI_H
#define HM_INI_H

#include <string>
#include <vector>

namespace hm {

class Ini {
public:
    Ini() = default;
    explicit Ini(const std::string &text);
    static Ini load(const std::string &path);
    bool save(const std::string &path) const;

    bool has(const std::string &section) const;
    bool has(const std::string &section, const std::string &key) const;
    std::string get(const std::string &section, const std::string &key) const;
    /* section "": the lines before the first [section] */
    void set(const std::string &section, const std::string &key, const std::string &value);
    std::string text() const;

private:
    int find(const std::string &section, const std::string &key, int *end) const;
    std::vector<std::string> lines_;
};

}
#endif
