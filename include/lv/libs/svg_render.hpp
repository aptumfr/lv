#pragma once

/**
 * @file svg_render.hpp
 * @brief Wrapper for LVGL's compiled SVG render objects: private API
 *
 * LVGL 9.6 moved the SVG render objects to its private API (lvgl_private.h),
 * which may change in any LVGL release. Prefer lv/libs/svg.hpp, which draws a
 * parsed document; this header is not part of lv/lv.hpp.
 */

#include "svg.hpp"
#include "../core/lvgl_private.hpp"

#if LV_USE_SVG

namespace lv::svg::c {
// As in svg.hpp: LVGL's private lv_svg_render.h has no extern "C" either.
extern "C" {
void                 lv_svg_render_init(const lv_svg_render_hal_t* hal);
lv_svg_render_obj_t* lv_svg_render_create(const lv_svg_node_t* svg_doc);
void                 lv_svg_render_delete(lv_svg_render_obj_t* render);
uint32_t             lv_svg_render_get_size(const lv_svg_render_obj_t* render);
lv_result_t          lv_svg_render_get_viewport_size(const lv_svg_render_obj_t* render, float* width, float* height);
void                 lv_draw_svg_render(lv_draw_vector_dsc_t* dsc, const lv_svg_render_obj_t* render);
}
} // namespace lv::svg::c

namespace lv::svg {

/**
 * @brief RAII wrapper for a compiled SVG render object
 *
 * Created from a Node, used for efficient repeated rendering.
 *
 * Size: sizeof(void*) — pointer-sized
 */
class RenderObj {
    lv_svg_render_obj_t* m_render = nullptr;

public:
    /// Create render object from an SVG DOM tree
    explicit RenderObj(const Node& doc) noexcept
        : m_render(c::lv_svg_render_create(doc.get())) {}

    /// Adopt an existing render object
    struct adopt_t {};
    static constexpr adopt_t adopt{};
    RenderObj(adopt_t, lv_svg_render_obj_t* render) noexcept : m_render(render) {}

    ~RenderObj() noexcept {
        if (m_render) c::lv_svg_render_delete(m_render);
    }

    // Move-only
    RenderObj(const RenderObj&) = delete;
    RenderObj& operator=(const RenderObj&) = delete;

    RenderObj(RenderObj&& other) noexcept : m_render(other.m_render) {
        other.m_render = nullptr;
    }

    RenderObj& operator=(RenderObj&& other) noexcept {
        if (this != &other) {
            if (m_render) c::lv_svg_render_delete(m_render);
            m_render = other.m_render;
            other.m_render = nullptr;
        }
        return *this;
    }

    // ==================== Getters ====================

    /// Get total memory size of render objects
    [[nodiscard]] uint32_t size() const noexcept {
        return c::lv_svg_render_get_size(m_render);
    }

    /// Get SVG viewport dimensions
    [[nodiscard]] bool viewport_size(float& width, float& height) const noexcept {
        return c::lv_svg_render_get_viewport_size(m_render, &width, &height) == LV_RESULT_OK;
    }

    /// Render to a vector graphics descriptor
    void draw(lv_draw_vector_dsc_t* dsc) const noexcept {
        c::lv_draw_svg_render(dsc, m_render);
    }

    /// Get underlying render object pointer
    [[nodiscard]] lv_svg_render_obj_t* get() noexcept { return m_render; }
    [[nodiscard]] const lv_svg_render_obj_t* get() const noexcept { return m_render; }

    /// Check if valid
    [[nodiscard]] explicit operator bool() const noexcept { return m_render != nullptr; }
};

/// Initialize SVG renderer with HAL callbacks
inline void init(const lv_svg_render_hal_t* hal) noexcept {
    c::lv_svg_render_init(hal);
}

static_assert(sizeof(RenderObj) == sizeof(void*), "svg::RenderObj must be pointer-sized");

} // namespace lv::svg

#endif // LV_USE_SVG
