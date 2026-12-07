#pragma once

/**
 * @file line.hpp
 * @brief Zero-cost wrapper for LVGL line widget
 */

#include <lv/core/lvgl.hpp>
#include "../core/object.hpp"
#include "../core/event.hpp"
#include "../core/style.hpp"

namespace lv {

/**
 * @brief Line widget wrapper
 *
 * Draws a line or polyline from an array of points.
 *
 * Size: sizeof(void*) - 4 or 8 bytes
 */
class Line : public ObjectView,
            public ObjectMixin<Line>,
             public EventMixin<Line>,
             public StyleMixin<Line> {
public:
    constexpr Line() noexcept : ObjectView(nullptr) {}
    constexpr Line(wrap_t, lv_obj_t* obj) noexcept : ObjectView(obj) {}

    /// LVGL class pointer (for `is<T>() / as<T>()` type identification).
    static constexpr const lv_obj_class_t* class_ptr() noexcept { return &lv_line_class; }

    [[nodiscard]] static Line create(lv_obj_t* parent) {
        return Line(wrap, lv_line_create(parent));
    }
    [[nodiscard]] static Line create(ObjectView parent) {
        return create(parent.get());
    }

    // ==================== Points ====================

    /// Set points array (must remain valid while line exists: LVGL keeps the
    /// pointer). lv_point_precise_t only: an lv_point_t array, even of the same
    /// size without LV_USE_FLOAT, is a different type LVGL may not read through
    /// this pointer. Declare the array as lv_point_precise_t instead.
    Line& points(const lv_point_precise_t* point_array, uint32_t point_count) noexcept {
        lv_line_set_points(m_obj, point_array, point_count);
        return *this;
    }

    // Removed: lv_point_t points. A compile error here means the array must be declared as lv_point_precise_t:
    Line& points(const lv_point_t*, uint32_t) = delete; // declare the points as lv_point_precise_t (LVGL keeps the pointer)


    // ==================== Appearance ====================

    /// Invert Y axis (0 at bottom instead of top)
    Line& y_invert(bool enable) noexcept {
        lv_line_set_y_invert(m_obj, enable);
        return *this;
    }

    /// Check if Y is inverted
    [[nodiscard]] bool y_invert() const noexcept {
        return lv_line_get_y_invert(m_obj);
    }

    // ==================== Style Shortcuts ====================

    /// Set line color
    Line& color(lv_color_t c) noexcept {
        lv_obj_set_style_line_color(m_obj, c, 0);
        return *this;
    }

    /// Set line stroke width (the drawn line thickness, NOT the widget's
    /// bounding box width — use the inherited width()/size() from
    /// ObjectMixin for the latter).
    Line& line_width(int32_t w) noexcept {
        lv_obj_set_style_line_width(m_obj, w, 0);
        return *this;
    }

    /// Set rounded line ends
    Line& rounded(bool enable = true) noexcept {
        lv_obj_set_style_line_rounded(m_obj, enable, 0);
        return *this;
    }

    /// Set line opacity
    Line& line_opa(lv_opa_t opa) noexcept {
        lv_obj_set_style_line_opa(m_obj, opa, 0);
        return *this;
    }

    // ==================== Generated Wrappers ====================
#include "line.gen.hpp"
};

} // namespace lv
