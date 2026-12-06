#pragma once

/**
 * @file lvgl_private.hpp
 * @brief LVGL's private API, for the lv headers that need it
 *
 * Every lv header reaching into LVGL's private API includes it through this
 * file. In LVGL 9.6 some private headers (lv_svg_render.h) declare their
 * functions without extern "C", so from C++ they would be looked for under
 * mangled names: the include is wrapped here, once, before any other.
 */

#include "lvgl.hpp"

extern "C" {
#include <lvgl_private.h>
}
