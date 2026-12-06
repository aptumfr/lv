#pragma once

/**
 * @file flags.hpp
 * @brief Object flags, set and read through LVGL 9.6's per-flag functions
 *
 * LVGL 9.6 deprecates lv_obj_add_flag(), lv_obj_remove_flag(),
 * lv_obj_has_flag() and their kin, logs each call, and removes them in v10.
 * Each flag has a setter and a getter instead (lv_obj_set_hidden(),
 * lv_obj_is_hidden()). These functions take flags as the old ones did, one or
 * several OR-ed, and call those.
 */

#include <lv/core/lvgl.hpp>
#include <cstdint>

namespace lv {

namespace detail {

struct FlagAccess {
    std::uint32_t flag;
    void (*set)(lv_obj_t*, bool);
    bool (*get)(const lv_obj_t*);
};

// LV_OBJ_FLAG_SCROLL_CHAIN is the two chain flags; LV_OBJ_FLAG_FLEX_IN_NEW_TRACK
// is LV_OBJ_FLAG_LAYOUT_1.
inline constexpr FlagAccess flag_access[] = {
    {LV_OBJ_FLAG_HIDDEN, lv_obj_set_hidden, lv_obj_is_hidden},
    {LV_OBJ_FLAG_CLICKABLE, lv_obj_set_clickable, lv_obj_is_clickable},
    {LV_OBJ_FLAG_CLICK_FOCUSABLE, lv_obj_set_click_focusable, lv_obj_is_click_focusable},
    {LV_OBJ_FLAG_CHECKABLE, lv_obj_set_checkable, lv_obj_is_checkable},
    {LV_OBJ_FLAG_SCROLLABLE, lv_obj_set_scrollable, lv_obj_is_scrollable},
    {LV_OBJ_FLAG_SCROLL_ELASTIC, lv_obj_set_scroll_elastic, lv_obj_is_scroll_elastic},
    {LV_OBJ_FLAG_SCROLL_MOMENTUM, lv_obj_set_scroll_momentum, lv_obj_is_scroll_momentum},
    {LV_OBJ_FLAG_SCROLL_ONE, lv_obj_set_scroll_one, lv_obj_is_scroll_one},
    {LV_OBJ_FLAG_SCROLL_CHAIN_HOR, lv_obj_set_scroll_chain_hor, lv_obj_is_scroll_chain_hor},
    {LV_OBJ_FLAG_SCROLL_CHAIN_VER, lv_obj_set_scroll_chain_ver, lv_obj_is_scroll_chain_ver},
    {LV_OBJ_FLAG_SCROLL_ON_FOCUS, lv_obj_set_scroll_on_focus, lv_obj_is_scroll_on_focus},
    {LV_OBJ_FLAG_SCROLL_WITH_ARROW, lv_obj_set_scroll_with_arrow, lv_obj_is_scroll_with_arrow},
    {LV_OBJ_FLAG_SNAPPABLE, lv_obj_set_snappable, lv_obj_is_snappable},
    {LV_OBJ_FLAG_PRESS_LOCK, lv_obj_set_press_lock, lv_obj_is_press_lock},
    {LV_OBJ_FLAG_EVENT_BUBBLE, lv_obj_set_event_bubble, lv_obj_is_event_bubble},
    {LV_OBJ_FLAG_GESTURE_BUBBLE, lv_obj_set_gesture_bubble, lv_obj_is_gesture_bubble},
    {LV_OBJ_FLAG_ADV_HITTEST, lv_obj_set_adv_hittest, lv_obj_is_adv_hittest},
    {LV_OBJ_FLAG_IGNORE_LAYOUT, lv_obj_set_ignore_layout, lv_obj_is_ignore_layout},
    {LV_OBJ_FLAG_FLOATING, lv_obj_set_floating, lv_obj_is_floating},
    {LV_OBJ_FLAG_SEND_DRAW_TASK_EVENTS, lv_obj_set_send_draw_task_events, lv_obj_is_send_draw_task_events},
    {LV_OBJ_FLAG_OVERFLOW_VISIBLE, lv_obj_set_overflow_visible, lv_obj_is_overflow_visible},
    {LV_OBJ_FLAG_EVENT_TRICKLE, lv_obj_set_event_trickle, lv_obj_is_event_trickle},
    {LV_OBJ_FLAG_STATE_TRICKLE, lv_obj_set_state_trickle, lv_obj_is_state_trickle},
    {LV_OBJ_FLAG_LAYOUT_1, lv_obj_set_flex_in_new_track, lv_obj_is_flex_in_new_track},
};

inline constexpr std::uint32_t user_flags = LV_OBJ_FLAG_USER_1 | LV_OBJ_FLAG_USER_2 | LV_OBJ_FLAG_USER_3
                                            | LV_OBJ_FLAG_USER_4;

// Flags no function sets one at a time: those LVGL keeps for its layouts and
// widgets (LV_OBJ_FLAG_LAYOUT_2, LV_OBJ_FLAG_WIDGET_1 and _2).
inline void set_other_flags(lv_obj_t* obj, std::uint32_t flags, bool on) noexcept {
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
    lv_obj_set_flag(obj, static_cast<lv_obj_flag_t>(flags), on);
#pragma GCC diagnostic pop
}

inline bool has_other_flags(const lv_obj_t* obj, std::uint32_t flags) noexcept {
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
    return lv_obj_has_flag(obj, static_cast<lv_obj_flag_t>(flags));
#pragma GCC diagnostic pop
}

} // namespace detail

/// Set (`on`) or clear the flags given, one or several OR-ed
inline void set_flags(lv_obj_t* obj, lv_obj_flag_t flags, bool on) noexcept {
    std::uint32_t left = flags;
    for (const auto& access : detail::flag_access) {
        if (left & access.flag) {
            access.set(obj, on);
            left &= ~access.flag;
        }
    }
    for (std::uint32_t bit = 0; bit < 4; ++bit) {
        const std::uint32_t flag = static_cast<std::uint32_t>(LV_OBJ_FLAG_USER_1) << bit;
        if (left & flag)
            lv_obj_set_user_flag(obj, bit, on);
    }
    left &= ~detail::user_flags;
    if (left)
        detail::set_other_flags(obj, left, on);
}

/// Whether the object has all the flags given, one or several OR-ed
[[nodiscard]] inline bool has_flags(const lv_obj_t* obj, lv_obj_flag_t flags) noexcept {
    std::uint32_t left = flags;
    for (const auto& access : detail::flag_access) {
        if (left & access.flag) {
            if (!access.get(obj))
                return false;
            left &= ~access.flag;
        }
    }
    for (std::uint32_t bit = 0; bit < 4; ++bit) {
        const std::uint32_t flag = static_cast<std::uint32_t>(LV_OBJ_FLAG_USER_1) << bit;
        // lv_obj_get_user_flag() takes a non-const object, which it only reads
        if ((left & flag) && !lv_obj_get_user_flag(const_cast<lv_obj_t*>(obj), bit))
            return false;
    }
    left &= ~detail::user_flags;
    return !left || detail::has_other_flags(obj, left);
}

/// Whether the object has at least one of the flags given
[[nodiscard]] inline bool has_any_flag(const lv_obj_t* obj, lv_obj_flag_t flags) noexcept {
    for (std::uint32_t bit = 0; bit < 32; ++bit) {
        const std::uint32_t flag = 1u << bit;
        if ((flags & flag) && has_flags(obj, static_cast<lv_obj_flag_t>(flag)))
            return true;
    }
    return false;
}

} // namespace lv
