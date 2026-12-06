#pragma once

/**
 * @file version.hpp
 * @brief LVGL version detection for conditional API support
 */

#include <lv/core/lvgl.hpp>

/// Check if the LVGL version is at least major.minor.patch
#ifndef LV_VERSION_AT_LEAST
#define LV_VERSION_AT_LEAST(major, minor, patch) \
    ((LVGL_VERSION_MAJOR > (major)) || \
     (LVGL_VERSION_MAJOR == (major) && LVGL_VERSION_MINOR > (minor)) || \
     (LVGL_VERSION_MAJOR == (major) && LVGL_VERSION_MINOR == (minor) && LVGL_VERSION_PATCH >= (patch)))
#endif

// The wrappers (their generated parts above all) follow LVGL 9.6's API: its
// per-flag setters, its public headers, its deprecations.
#if !LV_VERSION_AT_LEAST(9, 6, 0)
#error "lv needs LVGL 9.6 or later"
#endif

// What the wrappers use whatever a program creates: the flex and grid style
// properties (StyleMixin), and the observer's subjects (State, bindings).
#if !LV_USE_FLEX
#error "lv needs LVGL's flex layout: set LV_USE_FLEX 1 (CONFIG_LV_USE_FLEX)"
#endif
#if !LV_USE_GRID
#error "lv needs LVGL's grid layout: set LV_USE_GRID 1 (CONFIG_LV_USE_GRID)"
#endif
#if !LV_USE_OBSERVER
#error "lv needs LVGL's observer: set LV_USE_OBSERVER 1 (CONFIG_LV_USE_OBSERVER)"
#endif
