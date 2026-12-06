#pragma once

/**
 * @file init.hpp
 * @brief Starting and stopping LVGL
 *
 * Kept apart from app.hpp (which includes it) so that code needing only these,
 * such as an animation library, does not include the platform headers app.hpp's
 * sleep helpers use.
 */

#include <lv/core/lvgl.hpp>

namespace lv {

/**
 * @brief Initialize LVGL
 *
 * Must be called before creating any displays or widgets.
 */
inline void init() noexcept {
    lv_init();
}

/**
 * @brief Deinitialize LVGL
 *
 * Call when shutting down the application.
 */
inline void deinit() noexcept {
    lv_deinit();
}

/// Whether init() ran and deinit() has not since
[[nodiscard]] inline bool is_initialized() noexcept {
    return lv_is_initialized();
}

} // namespace lv
