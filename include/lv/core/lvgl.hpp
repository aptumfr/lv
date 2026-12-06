#pragma once

/**
 * @file lvgl.hpp
 * @brief LVGL's public API, as every lv header includes it
 *
 * LVGL's headers are C. lvgl.h has no extern "C" of its own, and some of the
 * headers it includes have none either (LVGL 9.6's image/lv_svg.h): included
 * from C++ as they are, their functions would be looked for under mangled
 * names and fail to link. Whichever file includes lvgl.h first decides, so lv
 * includes it only through here, wrapped.
 */

extern "C" {
#include <lvgl.h>
}
