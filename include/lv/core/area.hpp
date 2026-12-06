#pragma once

/**
 * @file area.hpp
 * @brief lv::Area: an lv_area_t with LVGL's area functions as methods
 */

#include <lv/core/lvgl.hpp>

namespace lv {

/**
 * @brief A rectangle (x1, y1) to (x2, y2), both corners included, as LVGL's
 * lv_area_t, which it holds by value
 *
 * Pointer-free and copyable; converts to and from lv_area_t. Its methods are
 * LVGL's lv_area_* functions (generated): a.get_width(), a.set_pos(x, y)...
 * lv::area(x1, y1, x2, y2) returns a plain lv_area_t instead.
 */
class Area {
    lv_area_t m_area{};

public:
    constexpr Area() noexcept = default;
    constexpr Area(int32_t x1, int32_t y1, int32_t x2, int32_t y2) noexcept : m_area{x1, y1, x2, y2} {}
    constexpr Area(const lv_area_t& area) noexcept : m_area(area) {}

    [[nodiscard]] constexpr lv_area_t* get() noexcept { return &m_area; }
    [[nodiscard]] constexpr const lv_area_t* get() const noexcept { return &m_area; }
    /// A copy of the lv_area_t held (get() points at the held one). By value,
    /// so that `const lv_area_t& r = lv::Area{...};` binds to a copy the
    /// reference keeps alive, not into a temporary Area gone at the semicolon.
    [[nodiscard]] constexpr operator lv_area_t() const noexcept { return m_area; }

    // ==================== Generated Wrappers ====================
#include "area.gen.hpp"
};

} // namespace lv
