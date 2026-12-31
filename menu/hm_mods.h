/* Asking recomp-ui's interface to the mods what is switched on. */
#ifndef HM_MODS_H
#define HM_MODS_H

#include <cstring>
#include <string>

#include "recomp_launcher.h"

namespace hm {

inline bool mod_on(const RecompLauncherCModProvider *m, const char *feature) {
    RecompLauncherCModFeature f;
    for (int i = 0; m && m->feature_count && m->feature_get && i < m->feature_count(m->ctx); i++) {
        std::memset(&f, 0, sizeof f);
        if (m->feature_get(m->ctx, i, &f) && !std::strcmp(f.id, feature)) return f.enabled != 0;
    }
    return false;
}

/* "4:3", "16:9" or "21:9", as the player has chosen it */
inline std::string chosen_aspect(const RecompLauncherCModProvider *m) {
    if (!mod_on(m, "widescreen")) return "4:3";
    RecompLauncherCModOption o;
    std::memset(&o, 0, sizeof o);
    return m->feature_option_get && m->feature_option_get(m->ctx, "hogsofwar.presentation.widescreen", "widescreen", 0, &o) &&
                   !std::strcmp(o.value, "21:9") ? "21:9" : "16:9";
}

}
#endif
