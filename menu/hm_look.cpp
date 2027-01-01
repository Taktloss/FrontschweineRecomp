#include "hm_look.h"

#include "cpu_state.h"
#include "gpu.h"
#include "gpu_gl_renderer.h"
#include "gpu_hd_textures.h"
#include "mod_plugins.h"

extern "C" int psx_debug_display_aspect(int num, int den, int adaptive);

namespace hm {
namespace {

/* What the runtime changes at once through the options of its own mods, and what the console did there. */
const struct { const char *feature, *option, *plain; } kLive[8] = {
    {"internal-resolution", "resolution", "1x"},
    {"image-filtering", "texture_filtering", "nearest"},
    {"image-filtering", "dithering", "native"},
    {"image-filtering", "upscaling", "off"},
    {"post-processing", "antialiasing", "off"},
    {"post-processing", "bloom", "off"},
    {"crt-filter", "screen_model", "raw"},
    {"crt-filter", "scanlines", "off"},
};

/* The tile under a pig (SLES-02767): 32 x 32, subtracted, modulated with 0x30. */
const GpuBlobShadow kShadow = {0x5d, 784, 234, 168, 96, 32, 0x30, 68};

std::string package(const char *feature) { return std::string("psx.enhancement.") + feature; }

}

void show_aspect(const std::string &a) {
    psx_debug_display_aspect(a == "21:9" ? 21 : a == "16:9" ? 16 : 4, a == "4:3" ? 3 : 9, 0);
}

void Look::leave_improvements() {
    plain_ = true;
    hd_ = gpu_hd_textures_shown();
    edges_ = gte_geometry_correction_enabled();
    textures_ = gpu_texture_correction_enabled();
    gpu_hd_textures_set_shown(0);
    if (edges_) gte_geometry_correction_set(0);
    if (textures_) gpu_texture_correction_set(0);
    for (int i = 0; i < 8; i++) {
        const auto &l = kLive[i];
        const std::string p = package(l.feature);
        values_[i][0] = 0;
        if (psx_mod_option_value(p.c_str(), l.feature, l.option, values_[i], sizeof values_[i]))
            psx_mod_set_option_live(p.c_str(), l.feature, l.option, l.plain);
    }
}

void Look::restore() {
    gl_renderer_set_blob_shadow(nullptr);
    if (narrow_) show_aspect(aspect_);
    narrow_ = false;
    if (!plain_) return;
    plain_ = false;
    gpu_hd_textures_set_shown(hd_);
    if (edges_) gte_geometry_correction_set(1);
    if (textures_) gpu_texture_correction_set(1);
    for (int i = 0; i < 8; i++)
        if (values_[i][0])
            psx_mod_set_option_live(package(kLive[i].feature).c_str(), kLive[i].feature, kLive[i].option, values_[i]);
}

void Look::tick(bool original, bool shadows, bool online, const std::string &aspect) {
    gl_renderer_set_blob_shadow(shadows && !original ? &kShadow : nullptr);
    if (original && !plain_) leave_improvements();
    if (!original && plain_) restore();
    aspect_ = aspect;
    /* in a network game the shape of the picture is the host's for all */
    if (original && !narrow_ && !online && aspect != "4:3") {
        show_aspect("4:3");
        narrow_ = true;
    }
}

}
