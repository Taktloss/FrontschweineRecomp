#include "hm_text.h"

#include <cstring>

namespace hm {
namespace {

const char *const kText[][2] = {
#define HM_TEXT(id, de, en) {de, en},
#include "hm_text.inc"
#undef HM_TEXT
};

Lang g_lang = Lang::De;

}

const char *text_in(Lang l, Text t) { return kText[(int)t][(int)l]; }
const char *T(Text t) { return text_in(g_lang, t); }
void set_language(Lang l) { g_lang = l; }
Lang language() { return g_lang; }
const char *language_code(Lang l) { return l == Lang::En ? "en" : "de"; }

std::string fill(const char *pattern, const std::string &a) {
    std::string out = pattern;
    if (const size_t at = out.find("%1"); at != out.npos) out.replace(at, 2, a);
    return out;
}

}
