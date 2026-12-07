#pragma once

/**
 * @file state.hpp
 * @brief Zero-allocation reactive state using LVGL's observer system
 *
 * State<T> wraps lv_subject_t for reactive updates without heap allocation.
 * The subject is embedded in the State object (stack-allocated when State is on stack).
 */

#include <lv/core/lvgl.hpp>
#include <type_traits>
#include <cstdint>
#include <cstring>
#include <concepts>

// Only available if LVGL observer is enabled
#if LV_USE_OBSERVER

namespace lv {

/**
 * @brief Reactive state container (stack-allocated)
 *
 * Wraps LVGL's lv_subject_t for reactive data binding.
 * When state changes, all bound widgets automatically update.
 *
 * One value, one place. For the types LVGL's subjects hold themselves
 * (integers up to 32 bits and bool, pointers, lv_color_t, and float with
 * LV_USE_FLOAT) the value lives in the subject: get() reads it from there, so
 * it is what bound widgets and observers see, after any clamping by LVGL and
 * after a write through subject(). Other trivially copyable types are stored in
 * the State, the subject pointing at them.
 *
 * Size: sizeof(lv_subject_t), plus sizeof(T) for the stored types
 * Heap allocation: NONE
 *
 * @tparam T Value type (int32_t, bool, lv_color_t, pointer types, float, others stored)
 */
template<typename T>
class State {
    static_assert(std::is_trivially_copyable_v<T>,
        "State<T> requires trivially copyable types for zero-cost operation");

    static constexpr bool is_int   = std::is_integral_v<T> && sizeof(T) <= sizeof(int32_t);
    static constexpr bool is_ptr   = std::is_pointer_v<T>;
    static constexpr bool is_color = std::is_same_v<T, lv_color_t>;
#if LV_USE_FLOAT
    static constexpr bool is_float = std::is_same_v<T, float>;
#else
    static constexpr bool is_float = false;
#endif
    /// Whether the subject holds the value itself (else it points at m_value)
    static constexpr bool in_subject = is_int || is_ptr || is_color || is_float;

    struct NoStorage {};

    /// The storage for `initial`: the value itself, built from it directly (a
    /// stored type need not be default-constructible), or nothing
    static constexpr auto storage_for(const T& initial) noexcept {
        if constexpr (in_subject)
            return NoStorage{};
        else
            return initial;
    }

public:
    /// What get() returns: the value, read from the subject, for the types the
    /// subject holds; a reference to the stored value for the others
    using get_type = std::conditional_t<in_subject, T, const T&>;

private:
    lv_subject_t m_subject;
    /// Only for the types the subject does not hold
    [[no_unique_address]] std::conditional_t<in_subject, NoStorage, T> m_value;

    // LVGL 9.6 deprecates lv_subject_init_*() and lv_subject_deinit() for
    // lv_subject_create() and lv_subject_delete(), which allocate the subject.
    // State keeps it embedded, without allocating, while LVGL 9 has them; LVGL
    // 10 removes them.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
    // Type-specific initialization
    void init_subject(T initial) noexcept {
        if constexpr (is_int) {
            lv_subject_init_int(&m_subject, static_cast<int32_t>(initial));
        } else if constexpr (is_ptr) {
            lv_subject_init_pointer(&m_subject, const_cast<void*>(static_cast<const void*>(initial)));
        } else if constexpr (is_color) {
            lv_subject_init_color(&m_subject, initial);
#if LV_USE_FLOAT
        } else if constexpr (is_float) {
            lv_subject_init_float(&m_subject, initial);
#endif
        } else {
            // Stored here (m_value, built from initial): the subject points at it
            (void)initial;
            lv_subject_init_pointer(&m_subject, &m_value);
        }
    }

    void deinit_subject() noexcept {
        lv_subject_deinit(&m_subject);
    }
#pragma GCC diagnostic pop

    lv_subject_t* mutable_subject() const noexcept { return const_cast<lv_subject_t*>(&m_subject); }

public:
    /// Construct with initial value
    explicit State(T initial = T{}) noexcept : m_value(storage_for(initial)) {
        init_subject(initial);
    }

    /// Destructor
    ~State() noexcept {
        deinit_subject();
    }

    // Non-copyable (subjects can't be copied)
    State(const State&) = delete;
    State& operator=(const State&) = delete;

    // Non-movable (subjects have internal pointers)
    State(State&&) = delete;
    State& operator=(State&&) = delete;

    // ==================== Accessors ====================

    /// Current value: for the types the subject holds, read from it (by value:
    /// call get() again for a later value); else the stored value
    [[nodiscard]] get_type get() const noexcept {
        if constexpr (is_int) {
            return static_cast<T>(lv_subject_get_int(mutable_subject()));
        } else if constexpr (is_ptr) {
            return static_cast<T>(const_cast<void*>(lv_subject_get_pointer(mutable_subject())));
        } else if constexpr (is_color) {
            return lv_subject_get_color(mutable_subject());
#if LV_USE_FLOAT
        } else if constexpr (is_float) {
            return lv_subject_get_float(mutable_subject());
#endif
        } else {
            return m_value;
        }
    }

    /// Get value by implicit conversion (as get())
    [[nodiscard]] operator get_type() const noexcept {
        return get();
    }

    /// Set new value. For the types the subject holds, the value goes straight
    /// to LVGL, which applies its bounds (set_min_value(), set_max_value()),
    /// notifies the observers if what it kept changed, and records the value it
    /// replaced as previous(); get() then returns what it kept.
    void set(T new_value) noexcept {
        if constexpr (is_int) {
            lv_subject_set_int(&m_subject, static_cast<int32_t>(new_value));
        } else if constexpr (is_ptr) {
            lv_subject_set_pointer(&m_subject, const_cast<void*>(static_cast<const void*>(new_value)));
        } else if constexpr (is_color) {
            lv_subject_set_color(&m_subject, new_value);
#if LV_USE_FLOAT
        } else if constexpr (is_float) {
            lv_subject_set_float(&m_subject, new_value);
#endif
        } else {
            m_value = new_value;
            lv_subject_notify(&m_subject); // the subject points at the value, changed in place
        }
    }

    /// The value before the last change (the types the subject holds)
    [[nodiscard]] T previous() const noexcept
        requires in_subject
    {
        if constexpr (is_int) {
            return static_cast<T>(lv_subject_get_previous_int(mutable_subject()));
        } else if constexpr (is_ptr) {
            return static_cast<T>(const_cast<void*>(lv_subject_get_previous_pointer(mutable_subject())));
        } else if constexpr (is_color) {
            return lv_subject_get_previous_color(mutable_subject());
#if LV_USE_FLOAT
        } else {
            return lv_subject_get_previous_float(mutable_subject());
#endif
        }
    }

    /// Lowest value LVGL keeps (integer states)
    State& set_min_value(int32_t min_value) noexcept
        requires is_int
    {
        lv_subject_set_min_value_int(&m_subject, min_value);
        return *this;
    }

    /// Highest value LVGL keeps (integer states)
    State& set_max_value(int32_t max_value) noexcept
        requires is_int
    {
        lv_subject_set_max_value_int(&m_subject, max_value);
        return *this;
    }

#if LV_USE_FLOAT
    /// Lowest value LVGL keeps (float states)
    State& set_min_value(float min_value) noexcept
        requires is_float
    {
        lv_subject_set_min_value_float(&m_subject, min_value);
        return *this;
    }

    /// Highest value LVGL keeps (float states)
    State& set_max_value(float max_value) noexcept
        requires is_float
    {
        lv_subject_set_max_value_float(&m_subject, max_value);
        return *this;
    }
#endif

    /// Force notify all observers (even if value unchanged)
    void notify() noexcept {
        lv_subject_notify(&m_subject);
    }

    // ==================== Modifiers (for numeric types) ====================

    /// Increment value (for integral types)
    template<typename U = T>
        requires std::is_integral_v<U>
    void increment(U delta = 1) noexcept {
        set(get() + delta);
    }

    /// Decrement value (for integral types)
    template<typename U = T>
        requires std::is_integral_v<U>
    void decrement(U delta = 1) noexcept {
        set(get() - delta);
    }

    /// Prefix increment
    template<typename U = T>
        requires std::is_integral_v<U>
    State& operator++() noexcept {
        increment();
        return *this;
    }

    /// Prefix decrement
    template<typename U = T>
        requires std::is_integral_v<U>
    State& operator--() noexcept {
        decrement();
        return *this;
    }

    /// Add and assign
    template<typename U = T>
        requires std::is_integral_v<U>
    State& operator+=(U delta) noexcept {
        increment(delta);
        return *this;
    }

    /// Subtract and assign
    template<typename U = T>
        requires std::is_integral_v<U>
    State& operator-=(U delta) noexcept {
        decrement(delta);
        return *this;
    }

    // ==================== LVGL Integration ====================

    /// Get underlying subject for LVGL binding APIs
    [[nodiscard]] lv_subject_t* subject() noexcept {
        return &m_subject;
    }

    [[nodiscard]] const lv_subject_t* subject() const noexcept {
        return &m_subject;
    }

    /**
     * @brief Add observer with member function callback (zero-allocation)
     *
     * Uses LVGL's user_data to store instance pointer, callback is resolved
     * at compile time via template parameter.
     *
     * Supported types:
     * - Integral types <= 32 bits (int, short, bool, etc.)
     * - lv_color_t
     * - Pointer types
     * - Other trivially copyable types (accessed via pointer to stored value)
     *
     * @tparam MemFn Pointer to member function void(T) or void(const T&)
     * @param instance Pointer to object instance
     */
    template<auto MemFn, typename Instance>
        requires std::is_member_function_pointer_v<decltype(MemFn)>
    lv_observer_t* observe(Instance* instance) noexcept {
        return lv_subject_add_observer(&m_subject,
            [](lv_observer_t* observer, lv_subject_t* subject) {
                auto* inst = static_cast<Instance*>(lv_observer_get_user_data(observer));
                if constexpr (is_int) {
                    (inst->*MemFn)(static_cast<T>(lv_subject_get_int(subject)));
                } else if constexpr (is_color) {
                    (inst->*MemFn)(lv_subject_get_color(subject));
                } else if constexpr (is_ptr) {
                    (inst->*MemFn)(static_cast<T>(const_cast<void*>(lv_subject_get_pointer(subject))));
#if LV_USE_FLOAT
                } else if constexpr (is_float) {
                    (inst->*MemFn)(lv_subject_get_float(subject));
#endif
                } else {
                    // Fallback for other trivially copyable types stored via pointer
                    // The subject stores a pointer to the value in State::m_value
                    auto* value_ptr = static_cast<const T*>(lv_subject_get_pointer(subject));
                    (inst->*MemFn)(*value_ptr);
                }
            }, instance);
    }

    /**
     * @brief Add observer with C-style callback
     *
     * For direct LVGL integration when you need raw observer access.
     *
     * @param cb LVGL observer callback
     * @param user_data User data passed to callback
     */
    lv_observer_t* observe_raw(lv_observer_cb_t cb, void* user_data = nullptr) noexcept {
        return lv_subject_add_observer(&m_subject, cb, user_data);
    }

    /**
     * @brief Add observer tied to an LVGL object's lifecycle
     *
     * The observer is automatically removed when the target object is deleted.
     * This is useful for UI bindings where the observer should live as long as the widget.
     *
     * @param cb LVGL observer callback
     * @param target_obj The LVGL object to tie the observer's lifecycle to
     * @param user_data User data passed to callback
     */
    lv_observer_t* observe_obj(lv_observer_cb_t cb, lv_obj_t* target_obj, void* user_data = nullptr) noexcept {
        return lv_subject_add_observer_obj(&m_subject, cb, target_obj, user_data);
    }

    /**
     * @brief Add observer tied to an ObjectView's lifecycle
     *
     * Convenience overload accepting ObjectView instead of raw pointer.
     */
    template<typename ObjType>
        requires requires(ObjType o) { { o.get() } -> std::convertible_to<lv_obj_t*>; }
    lv_observer_t* observe_obj(lv_observer_cb_t cb, ObjType target_obj, void* user_data = nullptr) noexcept {
        return lv_subject_add_observer_obj(&m_subject, cb, target_obj.get(), user_data);
    }

    // ==================== Generated Wrappers ====================
#include "state.gen.hpp"
};


// ==================== Specialized State Types ====================

/// Integer state (most common)
using IntState = State<int32_t>;

/// Boolean state
using BoolState = State<bool>;

/// Color state
using ColorState = State<lv_color_t>;

// ==================== Zero-Cost Verification ====================

// Static assertions to verify State<T> overhead is minimal
// State must be exactly lv_subject_t + T (no vtable, no extra padding beyond alignment)
static_assert(sizeof(IntState) <= sizeof(lv_subject_t) + sizeof(int32_t) + alignof(lv_subject_t),
    "IntState should have minimal overhead over lv_subject_t + value");
static_assert(sizeof(BoolState) <= sizeof(lv_subject_t) + sizeof(bool) + alignof(lv_subject_t),
    "BoolState should have minimal overhead over lv_subject_t + value");
static_assert(sizeof(ColorState) <= sizeof(lv_subject_t) + sizeof(lv_color_t) + alignof(lv_subject_t),
    "ColorState should have minimal overhead over lv_subject_t + value");

// ==================== Observer Helper Functions ====================

/// Get target object from observer (for use in observer callbacks)
[[nodiscard]] inline lv_obj_t* observer_get_target_obj(lv_observer_t* observer) noexcept {
    return lv_observer_get_target_obj(observer);
}

/// Get target (void*) from observer (for use in observer callbacks)
[[nodiscard]] inline void* observer_get_target(lv_observer_t* observer) noexcept {
    return lv_observer_get_target(observer);
}

/// Get user data from observer (for use in observer callbacks)
[[nodiscard]] inline void* observer_get_user_data(lv_observer_t* observer) noexcept {
    return lv_observer_get_user_data(observer);
}

/// Get user data from observer with typed cast
template<typename T>
[[nodiscard]] inline T* observer_get_user_data(lv_observer_t* observer) noexcept {
    return static_cast<T*>(lv_observer_get_user_data(observer));
}

/// Get int value from subject (for use in observer callbacks)
[[nodiscard]] inline int32_t subject_get_int(lv_subject_t* subject) noexcept {
    return lv_subject_get_int(subject);
}

/// Get color value from subject (for use in observer callbacks)
[[nodiscard]] inline lv_color_t subject_get_color(lv_subject_t* subject) noexcept {
    return lv_subject_get_color(subject);
}

/// Get pointer from subject (for use in observer callbacks)
[[nodiscard]] inline const void* subject_get_pointer(lv_subject_t* subject) noexcept {
    return lv_subject_get_pointer(subject);
}

/// Get pointer from subject with typed cast
template<typename T>
[[nodiscard]] inline T* subject_get_pointer(lv_subject_t* subject) noexcept {
    return const_cast<T*>(static_cast<const T*>(lv_subject_get_pointer(subject)));
}

} // namespace lv

#endif // LV_USE_OBSERVER
