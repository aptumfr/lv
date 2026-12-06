#pragma once

/**
 * @file matrix.hpp
 * @brief lv::Matrix: an lv_matrix_t with LVGL's matrix functions as methods
 */

#include <lv/core/lvgl.hpp>

#if LV_USE_MATRIX

namespace lv {

/**
 * @brief A 3x3 transform matrix, as LVGL's lv_matrix_t, which it holds by value
 *
 * Starts as the identity. Its methods are LVGL's lv_matrix_* functions
 * (generated): m.translate(10, 0), m.scale(2, 2), m.rotate(45)...
 */
class Matrix {
    lv_matrix_t m_matrix;

public:
    Matrix() noexcept { identity(); }
    explicit Matrix(const lv_matrix_t& matrix) noexcept : m_matrix(matrix) {}

    [[nodiscard]] lv_matrix_t* get() noexcept { return &m_matrix; }
    [[nodiscard]] const lv_matrix_t* get() const noexcept { return &m_matrix; }
    /// A copy of the lv_matrix_t held (get() points at the held one). By value,
    /// so that a reference bound to a temporary Matrix binds to a copy it keeps
    /// alive, not into the Matrix gone at the end of the statement.
    [[nodiscard]] operator lv_matrix_t() const noexcept { return m_matrix; }

    // ==================== Generated Wrappers ====================
#include "matrix.gen.hpp"
};

} // namespace lv

#endif // LV_USE_MATRIX
