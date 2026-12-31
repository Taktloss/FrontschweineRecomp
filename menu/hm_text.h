/* Every word of the menu, German and English. */
#ifndef HM_TEXT_H
#define HM_TEXT_H

#include <string>

namespace hm {

enum class Lang { De, En, Count };

enum class Text {
#define HM_TEXT(id, de, en) id,
#include "hm_text.inc"
#undef HM_TEXT
    Count
};

const char *T(Text t);
const char *text_in(Lang l, Text t);
void set_language(Lang l);
Lang language();
const char *language_code(Lang l);      /* as menu.ini keeps it */
std::string fill(const char *pattern, const std::string &a);  /* %1 */

}
#endif
