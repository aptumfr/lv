// LVGL first, as an application or a precompiled header may include it: its
// headers then declare their functions as the including file sees them. LVGL
// 9.6's SVG headers have no extern "C", so here they are C++ declarations.
// lv's SVG wrappers must still reach LVGL's C functions: this test passes if it
// links. (The calls are never made: no display is needed.)
#include <lvgl.h>
#include <lvgl_private.h>

#include <lv/libs/svg.hpp>
#include <lv/libs/svg_render.hpp>

int main(int argc, char**) {
#if LV_USE_SVG
    if (argc > 1000) {
        lv::svg::Node doc("<svg/>");
        lv::svg::draw(nullptr, doc);
        lv::svg::RenderObj render(doc);
        float w = 0, h = 0;
        (void)render.size();
        (void)render.viewport_size(w, h);
        render.draw(nullptr);
        lv::svg::init(nullptr);
    }
#endif
    return 0;
}
