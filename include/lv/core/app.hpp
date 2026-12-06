#pragma once

/**
 * @file app.hpp
 * @brief Application lifecycle management
 *
 * Provides RAII initialization and main loop helpers.
 */

#include <lv/core/lvgl.hpp>
#include <cstdint>

#include "init.hpp" // init(), deinit(), is_initialized()

#ifdef __unix__
#include <time.h>
#endif

#ifdef _WIN32
#include <windows.h>
#endif

namespace lv {


/**
 * @brief Sleep for milliseconds (platform-independent)
 */
inline void sleep_ms(uint32_t ms) noexcept {
#ifdef __unix__
    // Seconds and nanoseconds apart: ms * 1000 microseconds would overflow.
    timespec ts{static_cast<time_t>(ms / 1000), static_cast<long>(ms % 1000) * 1000000L};
    nanosleep(&ts, nullptr);
#elif defined(_WIN32)
    Sleep(ms);
#else
    // Fallback: busy wait (not recommended). Read-modify-write on a volatile
    // is deprecated in C++20, so keep the load and store as separate
    // volatile accesses.
    volatile uint64_t count = static_cast<uint64_t>(ms) * 1000;
    while (count != 0) { count = count - 1; }
#endif
}

namespace detail {
/// The longest the loop helpers sleep between two lv_timer_handler() calls.
inline constexpr uint32_t max_idle_wait_ms = LV_DEF_REFR_PERIOD;

/// How long to sleep after lv_timer_handler() returned `next_ms`: no longer
/// than max_idle_wait_ms, also when no timer is ready (LV_NO_TIMER_READY,
/// 0xFFFFFFFF), so input and run_with()'s callback keep being served. The
/// cost: an idle UI still wakes once a refresh period; a loop that must sleep
/// longer waits on its own events instead of these helpers.
[[nodiscard]] constexpr uint32_t idle_wait_ms(uint32_t next_ms) noexcept {
    return next_ms < max_idle_wait_ms ? next_ms : max_idle_wait_ms;
}
} // namespace detail

/**
 * @brief Run one iteration of the main loop
 *
 * Processes LVGL timers and returns time until next call needed.
 *
 * @return Milliseconds until next call needed
 */
inline uint32_t tick() noexcept {
    return lv_timer_handler();
}

/**
 * @brief Run the main loop forever
 *
 * This function never returns. Call after setting up UI.
 *
 * Usage:
 * @code
 * lv::init();
 * auto display = lv::X11Display("My App", 800, 480);
 * MyComponent app;
 * app.mount(lv::screen_active());
 * lv::run();  // Never returns
 * @endcode
 */
[[noreturn]] inline void run() noexcept {
    while (true) {
        sleep_ms(detail::idle_wait_ms(lv_timer_handler()));
    }
}

/**
 * @brief Run the main loop with a custom tick callback
 *
 * Allows injecting custom logic into the main loop.
 *
 * @param on_tick Called every iteration. Return false to exit.
 *
 * Usage:
 * @code
 * bool running = true;
 * lv::run_with([&]() {
 *     // Custom logic here
 *     return running;  // Return false to exit
 * });
 * @endcode
 */
template<typename F>
inline void run_with(F&& on_tick) {
    while (on_tick()) {
        sleep_ms(detail::idle_wait_ms(lv_timer_handler()));
    }
}

/**
 * @brief Run for a limited number of iterations (for testing)
 *
 * @param max_iterations Maximum number of loop iterations
 */
inline void run_for(uint32_t max_iterations) noexcept {
    for (uint32_t i = 0; i < max_iterations; ++i) {
        sleep_ms(detail::idle_wait_ms(lv_timer_handler()));
    }
}


/**
 * @brief RAII guard for LVGL initialization
 *
 * Automatically calls lv_init() on construction and lv_deinit() on destruction.
 *
 * Usage:
 * @code
 * int main() {
 *     lv::InitGuard guard;  // Calls lv_init()
 *     // ... create display and UI ...
 *     lv::run();
 * }  // guard destructor calls lv_deinit()
 * @endcode
 */
class InitGuard {
    bool m_initialized; ///< whether this guard called lv_init()

public:
    /// Initializes LVGL unless it already is (an outer guard, the application):
    /// then this guard leaves it as it is, at both ends. The guard that
    /// initialized LVGL must outlive the guards and the code that use it.
    InitGuard() noexcept : m_initialized(!lv_is_initialized()) {
        if (m_initialized)
            lv_init();
    }
    ~InitGuard() {
        if (m_initialized)
            lv_deinit();
    }

    // Non-copyable, non-movable
    InitGuard(const InitGuard&) = delete;
    InitGuard& operator=(const InitGuard&) = delete;
    InitGuard(InitGuard&&) = delete;
    InitGuard& operator=(InitGuard&&) = delete;
};

} // namespace lv
