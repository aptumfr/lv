# Changelog

## 2026-12-07

Changes since `master` at e6b0adb (April 2026).

### Requirements

- **LVGL 9.6 or later.** lv uses LVGL 9.6's names, and builds with LVGL's API
  maps off (`LV_DISABLE_API_MAPPING`). For LVGL 9.5, check out the tag
  `lvgl-9.5`, the last commit that targets it.

### Changes that can break existing code

Each item says what to change.

- **Destroying a component no longer calls `on_unmount()`.** By the time the
  base destructor runs, the derived class's members are already destroyed. The
  root is still deleted. If cleanup must run at destruction, call `unmount()` in
  the component's own destructor: `~MyComponent() { unmount(); }`. The same
  applies to your own delete callbacks that reach into the component's members.
- **An owning `lv::Timer` turns LVGL's auto-delete off.** After a finite repeat
  count, the timer pauses and stays until the `Timer` deletes it (`del()` or its
  destructor). Before, LVGL deleted it first and the `Timer` then deleted it
  again. `Timer::release()` turns auto-delete back on, so LVGL deletes a released
  timer once its count runs out. For a timer nobody owns, use
  `lv::timer_create()`.
- **`lv::grid_cell()` no longer stretches by default.** Each setter writes only
  the property it names, so alignments you don't set keep LVGL's default, start.
  Add `.stretch()` where a child should fill its cell:
  `lv::grid_cell(child).col(0).row(0).stretch();`
- **`Line::points()` no longer accepts `lv_point_t` points** (a compile error).
  LVGL keeps the pointer and reads it as `lv_point_precise_t`, a different type.
  Declare the array as `lv_point_precise_t`:
  `static const lv_point_precise_t pts[] = {{10, 20}, {30, 40}};`
- **`State<T>::get()` returns the value by value** for the types an LVGL subject
  holds itself (integers and bool, pointers, `lv_color_t`, `float`), read from
  the subject, so it matches what bound widgets see (LVGL clamps to the bounds;
  a write through `subject()` counts). `int n = state;` works as before. A
  `const int& r = state.get();` no longer follows later changes: call `get()`
  again. `State<float>` now holds a float subject.
- **`DrawBuf::from_image()` is removed** (a compile error). It pointed an owning
  buffer at the image's pixels, losing the buffer's own allocation. Choose who
  owns the pixels: `lv::DrawBufView::from_image()` views them,
  `lv::DrawBuf::copy_of_image()` returns a buffer owning a copy. A widget given
  the old buffer (a canvas) must be given the new one.
- **lv's CMake options are renamed** `LV_CPP_BUILD_*`, apart from LVGL's own
  `LV_*` options. An old command still configures, but silently builds what the
  defaults say:
  - `LV_BUILD_TESTS` is now `LV_CPP_BUILD_TESTS` (off by default):
    `cmake -B build -DLV_CPP_BUILD_TESTS=ON && cmake --build build && ctest --test-dir build`
  - `LV_BUILD_EXAMPLES` is now `LV_CPP_BUILD_EXAMPLES` (on by default)
  - `LV_BUILD_DEMOS` is now `LV_CPP_BUILD_DEMOS` (on by default)
- **`lv::svg::RenderObj` moved to `<lv/libs/svg_render.hpp>`**, as it needs
  LVGL's private API: include that header where `<lv/libs/svg.hpp>` was enough.

### Fixed

- A nested `lv::InitGuard`, or one made after the application called
  `lv_init()`, no longer shuts LVGL down when it goes.
- `lv::run()`, `run_with()` and `run_for()` no longer sleep forever when no LVGL
  timer is ready. Each wait is capped at one refresh period, so `run_with()`'s
  callback keeps being called. `lv::sleep_ms()` no longer overflows.
- `lv::draw::label(layer, text, area)` copies the text into the draw task, so a
  temporary or changing string can be drawn.
- `Object::reset()` given its own object keeps it, instead of deleting it and
  keeping the freed pointer.
- LVGL's SVG functions link from C++ whatever header included LVGL first. lv
  includes LVGL's headers through `lv/core/lvgl.hpp`, inside `extern "C"`.
- Generated headers no longer wrap LVGL's compatibility (API map) names.

### Added

- Non-owning handles with generated methods: `lv::TimerRef` (now with all of
  LVGL's timer functions except deletion and auto-delete), `lv::GroupRef`,
  `lv::StyleRef`, and `lv::EventDsc` for an object's event callbacks.
- `lv::obj_create(parent)` (a plain object) and `lv::timer_create(cb, ms, data)`
  (a timer nobody owns), both returning non-owning handles.
- `lv::Area` and `lv::Matrix`: value classes holding `lv_area_t` and
  `lv_matrix_t`, with LVGL's area and matrix functions as methods.
- `Event::key()`, `rotary_diff()` and `layer()`, plus generated methods for the
  other event and font functions.
- `Display::refresh_now()`, `lv::indev_search_obj()`, `lv::class_of()`,
  `lv::selector_part()`/`selector_state()`, `lv::tick_elaps()`,
  `lv::is_initialized()` (in the new `lv/core/init.hpp`), and `draw::line()` on
  an `lv_draw_line_dsc_t`.
- Generated methods on objects that a mention elsewhere in lv used to hide, such
  as `get_event_count()`, `get_event_dsc()`, `is_hidden()` and `get_display()`.
- The generator records the LVGL version it read (`scripts/generated_from.txt`).
  The test `lv_generated_up_to_date` checks that the committed headers match it
  when built against that version.
