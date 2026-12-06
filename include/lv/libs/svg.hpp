#pragma once

/**
 * @file svg.hpp
 * @brief Zero-cost wrapper for LVGL SVG rendering
 *
 * Provides RAII wrappers for SVG DOM parsing and rendering.
 *
 * Usage:
 *   lv::svg::Node doc(svg_data, data_len);
 *   lv::svg::draw(layer, doc);
 *
 * Compiled render objects (RenderObj) are LVGL's private API since 9.6:
 * lv/libs/svg_render.hpp wraps them.
 */

#include <lv/core/lvgl.hpp>
#include <cstring>

#if LV_USE_SVG

namespace lv::svg::c {
// LVGL's SVG functions, declared here with C linkage. LVGL 9.6's lv_svg.h
// declares them without extern "C", so whether a file that includes it first
// (an application including <lvgl.h> before lv, a precompiled header) sees them
// as C or C++ depends on that file; these declarations name the C symbols
// whatever was included before.
extern "C" {
lv_svg_node_t* lv_svg_load_data(const char* svg_data, uint32_t data_len);
void           lv_svg_node_delete(lv_svg_node_t* node);
void           lv_draw_svg(lv_layer_t* layer, const lv_svg_node_t* svg_doc);
}
} // namespace lv::svg::c

namespace lv::svg {

/**
 * @brief RAII wrapper for an SVG DOM tree
 *
 * Parses SVG data into a DOM tree. Deletes on destruction.
 *
 * Size: sizeof(void*) — pointer-sized
 */
class Node {
    lv_svg_node_t* m_node = nullptr;

public:
    /// Parse SVG data into a DOM tree
    Node(const char* svg_data, uint32_t data_len) noexcept
        : m_node(c::lv_svg_load_data(svg_data, data_len)) {}

    /// Parse SVG data (null-terminated string, auto-computes length)
    explicit Node(const char* svg_data) noexcept
        : m_node(svg_data ? c::lv_svg_load_data(svg_data, static_cast<uint32_t>(std::strlen(svg_data))) : nullptr) {}

    /// Adopt an existing node
    struct adopt_t {};
    static constexpr adopt_t adopt{};
    Node(adopt_t, lv_svg_node_t* node) noexcept : m_node(node) {}

    ~Node() noexcept {
        if (m_node) c::lv_svg_node_delete(m_node);
    }

    // Move-only
    Node(const Node&) = delete;
    Node& operator=(const Node&) = delete;

    Node(Node&& other) noexcept : m_node(other.m_node) {
        other.m_node = nullptr;
    }

    Node& operator=(Node&& other) noexcept {
        if (this != &other) {
            if (m_node) c::lv_svg_node_delete(m_node);
            m_node = other.m_node;
            other.m_node = nullptr;
        }
        return *this;
    }

    /// Get underlying node pointer
    [[nodiscard]] lv_svg_node_t* get() noexcept { return m_node; }
    [[nodiscard]] const lv_svg_node_t* get() const noexcept { return m_node; }

    /// Check if valid
    [[nodiscard]] explicit operator bool() const noexcept { return m_node != nullptr; }
};

// ==================== Free Functions ====================

/// Draw an SVG document directly to a layer (convenience, parses + renders)
inline void draw(lv_layer_t* layer, const Node& doc) noexcept {
    c::lv_draw_svg(layer, doc.get());
}

} // namespace lv::svg

#endif // LV_USE_SVG
