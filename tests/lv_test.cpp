#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <lv/lv.hpp>
#include <lv/draw/draw.hpp>
#include <string>

// ============================================================
// Headless LVGL display for runtime tests
// ============================================================

static constexpr int DISP_W = 320;
static constexpr int DISP_H = 240;
static lv_color_t s_buf[DISP_W * 10];
static bool s_lv_initialized = false;
static lv_display_t* s_disp = nullptr;

static void flush_cb(lv_display_t* d, const lv_area_t*, uint8_t*) {
    lv::Display(d).flush_ready();
}

struct LvglFixture {
    LvglFixture() {
        if (!s_lv_initialized) {
            lv::init();
            s_disp = lv::Display::create(DISP_W, DISP_H)
                         .flush_cb(flush_cb)
                         .buffers(s_buf, nullptr, sizeof(s_buf),
                                  LV_DISPLAY_RENDER_MODE_PARTIAL)
                         .get();
            s_lv_initialized = true;
        }
        // Clean screen children between tests
        lv::ObjectView(screen()).clean();
    }

    lv_obj_t* screen() { return lv::Display(s_disp).screen_active().get(); }

    void update_layout() { lv::ref(screen()).update_layout(); }
};

// ============================================================
// Zero-cost: sizeof checks
// ============================================================

TEST_CASE("zero-cost: pointer-sized types") {
    CHECK(sizeof(lv::ObjectView) == sizeof(void*));
    CHECK(sizeof(lv::ObjectRef) == sizeof(void*));
    CHECK(sizeof(lv::Label) == sizeof(void*));
    CHECK(sizeof(lv::Button) == sizeof(void*));
    CHECK(sizeof(lv::Slider) == sizeof(void*));
    CHECK(sizeof(lv::Box) == sizeof(void*));
}

// ============================================================
// ObjectRef
// ============================================================

TEST_CASE("ObjectRef: construction") {
    LvglFixture lv;

    SUBCASE("from raw pointer") {
        auto ref = lv::ref(lv.screen());
        CHECK(ref.get() == lv.screen());
    }

    SUBCASE("from ObjectView") {
        lv::ObjectView view(lv.screen());
        lv::ObjectRef ref(view);
        CHECK(ref.get() == lv.screen());
    }

    SUBCASE("null") {
        auto ref = lv::ref(nullptr);
        CHECK(ref.get() == nullptr);
    }
}

TEST_CASE("ObjectRef: fluent API") {
    LvglFixture lv;
    auto box = lv::Box::create(lv.screen());

    SUBCASE("ObjectMixin methods") {
        box.size(100, 50).hide().show();
        lv.update_layout();
        CHECK(box.get_width() == 100);
        CHECK(box.get_height() == 50);
    }

    SUBCASE("StyleMixin methods") {
        box.bg_opa(LV_OPA_COVER).radius(8).padding(10);
        CHECK(box.get_bg_opa() == LV_OPA_COVER);
        CHECK(box.get_radius() == 8);
        CHECK(box.get_pad_top() == 10);
    }

    SUBCASE("shadow styles") {
        box.shadow_width(10).shadow_opa(LV_OPA_50).shadow_spread(5);
        CHECK(box.get_shadow_width() == 10);
        CHECK(box.get_shadow_opa() == LV_OPA_50);
        CHECK(box.get_shadow_spread() == 5);
    }

    SUBCASE("outline styles") {
        box.outline_width(3).outline_opa(LV_OPA_COVER).outline_pad(2);
        CHECK(box.get_outline_width() == 3);
        CHECK(box.get_outline_opa() == LV_OPA_COVER);
        CHECK(box.get_outline_pad() == 2);
    }
}

// ============================================================
// child()/parent() return ObjectRef
// ============================================================

TEST_CASE("child/parent return ObjectRef") {
    LvglFixture lv;
    auto parent = lv::Box::create(lv.screen());
    auto child = lv::Box::create(parent);

    SUBCASE("child() returns ObjectRef with fluent API") {
        parent.child(0).hide();
        CHECK(parent.child(0).has_flag(LV_OBJ_FLAG_HIDDEN));
    }

    SUBCASE("parent() returns ObjectRef with fluent API") {
        child.parent().bg_opa(LV_OPA_COVER);
        CHECK(child.parent().get_bg_opa() == LV_OPA_COVER);
    }

    SUBCASE("chained navigation") {
        parent.child(0).parent().bg_opa(LV_OPA_50);
        CHECK(parent.get_bg_opa() == LV_OPA_50);
    }
}

// ============================================================
// Event::target() returns ObjectRef
// ============================================================

TEST_CASE("Event::target returns ObjectRef") {
    LvglFixture lv;
    auto btn = lv::Button::create(lv.screen());

    // Stateless lambda — verifies target() returns ObjectRef with fluent API
    btn.on_click([](lv::Event e) {
        e.target().bg_opa(LV_OPA_COVER);
    });

    CHECK(btn.get() != nullptr);
}

// ============================================================
// Style getters
// ============================================================

TEST_CASE("get_state returns full state bitmask") {
    LvglFixture lv;
    auto btn = lv::Button::create(lv.screen());

    // Initial state — typically empty
    lv_state_t initial = btn.get_state();
    CHECK((initial & LV_STATE_CHECKED) == 0);
    CHECK((initial & LV_STATE_DISABLED) == 0);

    // Add CHECKED — bitmask should reflect it, and has_state should agree
    btn.add_state(LV_STATE_CHECKED);
    CHECK((btn.get_state() & LV_STATE_CHECKED) != 0);
    CHECK(btn.has_state(LV_STATE_CHECKED));

    // Add DISABLED — both flags should now be set in the bitmask
    btn.add_state(LV_STATE_DISABLED);
    lv_state_t both = btn.get_state();
    CHECK((both & LV_STATE_CHECKED) != 0);
    CHECK((both & LV_STATE_DISABLED) != 0);

    // Remove CHECKED — bitmask loses it, keeps DISABLED
    btn.remove_state(LV_STATE_CHECKED);
    CHECK((btn.get_state() & LV_STATE_CHECKED) == 0);
    CHECK((btn.get_state() & LV_STATE_DISABLED) != 0);
}

TEST_CASE("object sibling ordering helpers") {
    LvglFixture lv;
    auto parent = lv::Box::create(lv.screen());
    auto first = lv::Button::create(parent);
    auto second = lv::Button::create(parent);
    auto third = lv::Button::create(parent);

    CHECK(first.get_index() == 0);
    CHECK(second.get_index() == 1);
    CHECK(third.get_index() == 2);

    third.move_to_index(0);
    CHECK(parent.child(0).get() == third.get());
    CHECK(parent.child(1).get() == first.get());
    CHECK(parent.child(2).get() == second.get());
    CHECK(third.get_index() == 0);
    CHECK(first.get_index() == 1);
    CHECK(second.get_index() == 2);

    first.swap(second);
    CHECK(parent.child(1).get() == second.get());
    CHECK(parent.child(2).get() == first.get());
    CHECK(second.get_index() == 1);
    CHECK(first.get_index() == 2);

    second.move_background();
    CHECK(parent.child(0).get() == second.get());
    CHECK(second.get_index() == 0);
}

TEST_CASE("object tree accessors and color_to_u32") {
    LvglFixture lv;
    auto screen = lv::ref(lv.screen());
    auto parent = lv::Box::create(screen);
    auto first = lv::Button::create(parent);
    auto middle = lv::Label::create(parent);
    auto third = lv::Button::create(parent);
    auto nested = lv::Label::create(first);

    CHECK(first.screen().get() == screen.get());
    CHECK(first.display().get() == lv::Display::get_default().get());

    CHECK(parent.child_count_by_type(&lv_button_class) == 2);
    CHECK(parent.child_by_type(0, &lv_button_class).get() == first.get());
    CHECK(parent.child_by_type(1, &lv_button_class).get() == third.get());

    CHECK(first.sibling(1).get() == middle.get());
    CHECK(first.sibling_by_type(1, &lv_button_class).get() == third.get());

    CHECK(first.get_index_by_type(&lv_button_class) == 0);
    CHECK(third.get_index_by_type(&lv_button_class) == 1);

    if constexpr (lv::has_obj_name) {
        parent.name("parent");
        first.name("first");
        middle.name("middle");
        third.name("third");
        nested.name("nested");

        CHECK(parent.find_by_name("nested").get() == nested.get());
        CHECK(parent.child_by_name("first/nested").get() == nested.get());
    }

    CHECK(lv::color_to_u32(lv::rgb(0x12, 0x34, 0x56)) == 0xFF123456u);
}

TEST_CASE("get_x/get_y and layout-vs-style dichotomy") {
    LvglFixture lv;
    auto box = lv::Box::create(lv.screen()).size(50, 30);

    // Set position via the fluent style setter
    box.pos(75, 42);

    // Style getters reflect the set value immediately
    CHECK(box.get_style_x() == 75);
    CHECK(box.get_style_y() == 42);
    CHECK(box.get_style_width() == 50);
    CHECK(box.get_style_height() == 30);

    // Layout-resolved getters require a layout pass
    lv.update_layout();
    CHECK(box.get_x() == 75);
    CHECK(box.get_y() == 42);
    CHECK(box.get_width() == 50);
    CHECK(box.get_height() == 30);
}

TEST_CASE("style getters match setters") {
    LvglFixture lv;
    auto box = lv::Box::create(lv.screen());

    box.bg_opa(LV_OPA_80);
    CHECK(box.get_bg_opa() == LV_OPA_80);

    box.border_width(3);
    CHECK(box.get_border_width() == 3);

    box.pad_top(15).pad_bottom(20).pad_left(25).pad_right(30);
    CHECK(box.get_pad_top() == 15);
    CHECK(box.get_pad_bottom() == 20);
    CHECK(box.get_pad_left() == 25);
    CHECK(box.get_pad_right() == 30);

    box.radius(12);
    CHECK(box.get_radius() == 12);

    box.opa(LV_OPA_70);
    CHECK(box.get_opa() == LV_OPA_70);

    box.translate_x(10).translate_y(20);
    CHECK(box.get_translate_x() == 10);
    CHECK(box.get_translate_y() == 20);

    box.margin_top(5).margin_bottom(10);
    CHECK(box.get_margin_top() == 5);
    CHECK(box.get_margin_bottom() == 10);

    box.min_width(50).max_width(200);
    CHECK(box.get_min_width() == 50);
    CHECK(box.get_max_width() == 200);
}

TEST_CASE("deprecated aliases forward correctly") {
    LvglFixture lv;
    auto box = lv::Box::create(lv.screen());

    box.opa(LV_OPA_60);
    box.translate_x(42);
    box.translate_y(84);

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
    CHECK(box.get_style_opa() == LV_OPA_60);
    CHECK(box.get_style_translate_x() == 42);
    CHECK(box.get_style_translate_y() == 84);
#pragma GCC diagnostic pop
}

// ============================================================
// Style with part selector
// ============================================================

TEST_CASE("style getters with part selector") {
    LvglFixture lv;
    auto slider = lv::Slider::create(lv.screen());

    slider.bg_opa(LV_OPA_50, LV_PART_INDICATOR);
    CHECK(slider.get_bg_opa(LV_PART_INDICATOR) == LV_OPA_50);
}

// ============================================================
// Visibility
// ============================================================

TEST_CASE("hide/show/visible") {
    LvglFixture lv;
    auto box = lv::Box::create(lv.screen());

    box.hide();
    CHECK(box.has_flag(LV_OBJ_FLAG_HIDDEN));

    box.show();
    CHECK_FALSE(box.has_flag(LV_OBJ_FLAG_HIDDEN));

    box.visible(false);
    CHECK(box.has_flag(LV_OBJ_FLAG_HIDDEN));

    box.visible(true);
    CHECK_FALSE(box.has_flag(LV_OBJ_FLAG_HIDDEN));
}

// ============================================================
// Flags
// ============================================================

TEST_CASE("add_flag/remove_flag") {
    LvglFixture lv;
    auto box = lv::Box::create(lv.screen());

    box.add_flag(LV_OBJ_FLAG_HIDDEN);
    CHECK(box.has_flag(LV_OBJ_FLAG_HIDDEN));

    box.remove_flag(LV_OBJ_FLAG_HIDDEN);
    CHECK_FALSE(box.has_flag(LV_OBJ_FLAG_HIDDEN));

    box.clickable(false);
    CHECK_FALSE(box.has_flag(LV_OBJ_FLAG_CLICKABLE));

    box.clickable(true);
    CHECK(box.has_flag(LV_OBJ_FLAG_CLICKABLE));
}

// ============================================================
// Grid layout
// ============================================================

#if LV_USE_GRID
TEST_CASE("grid layout methods") {
    LvglFixture lv;
    auto cont = lv::Box::create(lv.screen());

    static const int32_t col_dsc[] = {100, 200, LV_GRID_TEMPLATE_LAST};
    static const int32_t row_dsc[] = {50, 50, LV_GRID_TEMPLATE_LAST};

    cont.grid_dsc(col_dsc, row_dsc);

    auto child = lv::Box::create(cont);
    child.grid_cell(LV_GRID_ALIGN_STRETCH, 0, 1,
                    LV_GRID_ALIGN_STRETCH, 0, 1);

    lv.update_layout();
    CHECK(child.get_width() > 0);
}
#endif

// ============================================================
// Slider/Switch bind with State<T>
// ============================================================

#if LV_USE_OBSERVER
TEST_CASE("Slider::bind(State<int>)") {
    LvglFixture lv;
    auto slider = lv::Slider::create(lv.screen());
    lv::State<int> state{50};

    slider.bind(state);
    CHECK(slider.get() != nullptr);
}

TEST_CASE("Switch::bind(State<bool>)") {
    LvglFixture lv;
    auto sw = lv::Switch::create(lv.screen());
    lv::State<bool> state{false};

    sw.bind(state);
    CHECK(sw.get() != nullptr);
}

TEST_CASE("Label::bind_text(State<int>)") {
    LvglFixture lv;
    auto label = lv::Label::create(lv.screen());
    lv::State<int> state{42};

    label.bind_text(state, "Value: %d");
    CHECK(label.get() != nullptr);
}
#endif

// ============================================================
// Timer
// ============================================================

TEST_CASE("Timer once() disables auto-delete") {
    LvglFixture lv;
    int fire_count = 0;

    {
        lv::Timer timer([](lv_timer_t* t) {
            auto* count = lv::timer_ref(t).user_data_as<int>();
            (*count)++;
        }, 1, &fire_count);
        timer.once();

        // Make the timer ready and fire it
        timer.ready();
        lv::tick_inc(2);
        lv::timer_handler();

        // Timer fired
        CHECK(fire_count == 1);
        // Timer still valid (auto-delete disabled, LVGL paused it instead)
        CHECK(timer.get() != nullptr);
    }
    // Timer destructor runs here �� would crash if LVGL had already freed it
    CHECK(fire_count == 1);
}

TEST_CASE("TimerRef is copyable") {
    LvglFixture lv;
    lv::Timer timer([](lv_timer_t*) {}, 100);

    auto ref1 = lv::timer_ref(timer);
    auto ref2 = ref1; // copy
    CHECK(ref1.get() == ref2.get());

    ref1.pause();
    CHECK(ref1.is_paused());
    ref2.resume();
    CHECK_FALSE(ref2.is_paused());
}

TEST_CASE("TimerRef from raw pointer") {
    LvglFixture lv;
    lv::Timer timer([](lv_timer_t*) {}, 100);

    auto ref = lv::timer_ref(timer.get());
    CHECK(ref.get() == timer.get());
    ref.period(200);
}

TEST_CASE("const TimerRef mutating methods") {
    LvglFixture lv;
    lv::Timer timer([](lv_timer_t*) {}, 100);

    const auto ref = lv::timer_ref(timer);
    ref.pause();
    CHECK(ref.is_paused());
    ref.resume();
    CHECK_FALSE(ref.is_paused());
    ref.period(50);
    ref.ready();
    ref.reset();
}

// ============================================================
// lv::ref() free function
// ============================================================

TEST_CASE("lv::ref() wraps raw pointer") {
    LvglFixture lv;
    auto scr = lv::ObjectView(lv.screen());

    auto r = lv::ref(scr.get());
    CHECK(r.get() == scr.get());
    CHECK(r.child_count() == scr.child_count());
}

// ============================================================
// Component::root() returns ObjectRef
// ============================================================

class TestComponent : public lv::Component<TestComponent> {
public:
    bool mount_called = false;
    bool unmount_called = false;

    lv::ObjectView build(lv::ObjectView parent) {
        return lv::Box::create(parent).size(100, 50);
    }

    void on_mount() { mount_called = true; }
    void on_unmount() { unmount_called = true; }
};

TEST_CASE("Component::root() returns ObjectRef") {
    LvglFixture lv;
    TestComponent comp;
    comp.mount(lv::ObjectView(lv.screen()));

    comp.root().hide();
    CHECK(comp.root().has_flag(LV_OBJ_FLAG_HIDDEN));

    comp.root().show();
    CHECK_FALSE(comp.root().has_flag(LV_OBJ_FLAG_HIDDEN));
}

// ============================================================
// Phase 1 — Core lifecycle & ownership
// ============================================================

TEST_CASE("Object RAII") {
    LvglFixture lv;

    SUBCASE("constructor creates, destructor deletes") {
        uint32_t before = lv::ObjectView(lv.screen()).child_count();
        {
            lv::Object obj(lv.screen());
            CHECK(obj.get() != nullptr);
            CHECK(lv::ObjectView(lv.screen()).child_count() == before + 1);
        }
        CHECK(lv::ObjectView(lv.screen()).child_count() == before);
    }

    SUBCASE("move constructor transfers ownership") {
        lv::Object a(lv.screen());
        lv_obj_t* raw = a.get();
        lv::Object b(std::move(a));
        CHECK(b.get() == raw);
        CHECK(a.get() == nullptr);
    }

    SUBCASE("move assignment transfers ownership") {
        lv::Object a(lv.screen());
        lv::Object b(lv.screen());
        lv_obj_t* raw_a = a.get();
        uint32_t before = lv::ObjectView(lv.screen()).child_count();
        b = std::move(a);
        CHECK(b.get() == raw_a);
        CHECK(a.get() == nullptr);
        // old b was deleted
        CHECK(lv::ObjectView(lv.screen()).child_count() == before - 1);
    }

    SUBCASE("release surrenders ownership") {
        uint32_t before = lv::ObjectView(lv.screen()).child_count();
        lv::ObjectView released(nullptr);
        {
            lv::Object obj(lv.screen());
            released = lv::ObjectView(obj.release());
            CHECK(obj.get() == nullptr);
        }
        // Object was NOT deleted because ownership was released
        CHECK(lv::ObjectView(lv.screen()).child_count() == before + 1);
        released.del(); // manual cleanup
    }

    SUBCASE("reset replaces managed object") {
        lv::Object obj(lv.screen());
        lv::Object second(lv.screen());
        auto* second_raw = second.release();
        obj.reset(second_raw);
        CHECK(obj.get() == second_raw);
        // first was deleted by reset
    }
}

TEST_CASE("Component lifecycle") {
    LvglFixture lv;

    SUBCASE("mount/unmount/is_mounted") {
        TestComponent comp;
        CHECK_FALSE(comp.is_mounted());

        comp.mount(lv::ObjectView(lv.screen()));
        CHECK(comp.is_mounted());
        CHECK(comp.mount_called);
        CHECK(lv::ObjectView(lv.screen()).child_count() == 1);

        comp.unmount();
        CHECK_FALSE(comp.is_mounted());
        CHECK(comp.unmount_called);
        CHECK(lv::ObjectView(lv.screen()).child_count() == 0);
    }

    SUBCASE("destructor auto-unmounts") {
        {
            TestComponent comp;
            comp.mount(lv::ObjectView(lv.screen()));
            CHECK(lv::ObjectView(lv.screen()).child_count() == 1);
        }
        CHECK(lv::ObjectView(lv.screen()).child_count() == 0);
    }

    SUBCASE("external deletion tracked") {
        TestComponent comp;
        comp.mount(lv::ObjectView(lv.screen()));
        comp.root().del(); // simulate external deletion
        CHECK_FALSE(comp.is_mounted());
    }

    SUBCASE("from_obj recovers component pointer") {
        TestComponent comp;
        comp.mount(lv::ObjectView(lv.screen()));
        auto* recovered = TestComponent::from_obj(comp.root());
        CHECK(recovered == &comp);
    }

    SUBCASE("remount replaces old root") {
        TestComponent comp;
        comp.mount(lv::ObjectView(lv.screen()));
        CHECK(lv::ObjectView(lv.screen()).child_count() == 1);
        comp.mount(lv::ObjectView(lv.screen())); // remount
        CHECK(lv::ObjectView(lv.screen()).child_count() == 1);
        CHECK(comp.is_mounted());
    }

    SUBCASE("hide/show/visible") {
        TestComponent comp;
        comp.mount(lv::ObjectView(lv.screen()));
        CHECK(comp.is_visible());
        comp.hide();
        CHECK_FALSE(comp.is_visible());
        comp.show();
        CHECK(comp.is_visible());
        comp.visible(false);
        CHECK_FALSE(comp.is_visible());
    }
}

class TestScreenComp : public lv::ScreenComponent<TestScreenComp> {
public:
    lv::ObjectView build(lv::ObjectView parent) {
        return lv::Box::create(parent).size(100, 50);
    }
};

TEST_CASE("ScreenComponent") {
    LvglFixture lv;
    auto original_screen = lv::screen_active();

    SUBCASE("mount_screen creates screen + mounts") {
        TestScreenComp comp;
        auto scr = comp.mount_screen();
        CHECK(scr.get() != nullptr);
        CHECK(comp.is_mounted());
        CHECK(comp.screen().get() != nullptr);
        CHECK(comp.screen().get() != original_screen.get());
        // Restore
        lv::screen_load(original_screen);
    }

    SUBCASE("unmount_screen cleans both") {
        TestScreenComp comp;
        comp.mount_screen();
        comp.unmount_screen();
        CHECK_FALSE(comp.is_mounted());
        CHECK(comp.screen().get() == nullptr);
        lv::screen_load(original_screen);
    }

    SUBCASE("mount_and_load activates screen") {
        TestScreenComp comp;
        comp.mount_and_load();
        CHECK(comp.is_mounted());
        CHECK(lv::screen_active().get() == comp.screen().get());
        lv::screen_load(original_screen);
    }
}

// ============================================================
// Phase 1 — State<T> & observers
// ============================================================

#if LV_USE_OBSERVER
TEST_CASE("State<int> set/get round-trip") {
    LvglFixture lv;
    lv::State<int> state{42};

    CHECK(state.get() == 42);
    state.set(100);
    CHECK(state.get() == 100);
}

TEST_CASE("State<bool> set/get round-trip") {
    LvglFixture lv;
    lv::State<bool> state{false};

    CHECK(state.get() == false);
    state.set(true);
    CHECK(state.get() == true);
}

TEST_CASE("State<int> increment/decrement operators") {
    LvglFixture lv;
    lv::State<int> state{10};

    ++state;
    CHECK(state.get() == 11);

    --state;
    CHECK(state.get() == 10);

    state += 5;
    CHECK(state.get() == 15);

    state -= 3;
    CHECK(state.get() == 12);

    state.increment(10);
    CHECK(state.get() == 22);

    state.decrement(2);
    CHECK(state.get() == 20);
}

struct ObserverHelper {
    int last_value = -1;
    void on_change(int v) { last_value = v; }
};

TEST_CASE("State observer fires on change") {
    LvglFixture lv;
    lv::State<int> state{0};
    ObserverHelper helper;

    state.observe<&ObserverHelper::on_change>(&helper);
    // Observer fires immediately with initial value
    CHECK(helper.last_value == 0);

    state.set(42);
    CHECK(helper.last_value == 42);

    state.set(99);
    CHECK(helper.last_value == 99);
}

TEST_CASE("observe_obj auto-removes when widget deleted") {
    LvglFixture lv;
    lv::State<int> state{0};
    int observed = -1;

    auto box = lv::Box::create(lv.screen());
    state.observe_obj([](lv_observer_t* obs, lv_subject_t* subj) {
        auto* p = lv::observer_get_user_data<int>(obs);
        *p = lv::subject_get_int(subj);
    }, box, &observed);

    state.set(10);
    CHECK(observed == 10);

    // Delete the widget — observer should be removed
    box.del();
    state.set(20);
    // observed should NOT have been updated to 20
    CHECK(observed == 10);
}
#endif // LV_USE_OBSERVER

// ============================================================
// Phase 2 — Events
// ============================================================

TEST_CASE("Event: stateless lambda with lv_event_t*") {
    LvglFixture lv;
    auto btn = lv::Button::create(lv.screen());
    int result = 0;

    btn.on_raw(LV_EVENT_CLICKED, [](lv_event_t* e) {
        lv::Event evt(e);
        auto* r = evt.user_data_as<int>();
        *r = 1;
    }, &result);

    btn.send_event(LV_EVENT_CLICKED);
    CHECK(result == 1);
}

TEST_CASE("Event: stateless lambda with lv::Event") {
    LvglFixture lv;
    auto btn = lv::Button::create(lv.screen());

    btn.on_click([](lv::Event e) {
        e.target().bg_opa(LV_OPA_50);
    });

    btn.send_event(LV_EVENT_CLICKED);
    CHECK(btn.get_bg_opa() == LV_OPA_50);
}

struct EventTestHelper {
    int click_count = 0;
    lv_event_code_t last_code = LV_EVENT_ALL;

    void on_click_event(lv::Event e) {
        click_count++;
        last_code = e.code();
    }

    void on_click_raw(lv_event_t*) {
        click_count++;
    }

    void on_click_simple() {
        click_count++;
    }
};

TEST_CASE("Event: member function pointer") {
    LvglFixture lv;
    EventTestHelper helper;

    SUBCASE("member fn with lv::Event") {
        auto btn = lv::Button::create(lv.screen());
        btn.on<&EventTestHelper::on_click_event>(LV_EVENT_CLICKED, &helper);
        btn.send_event(LV_EVENT_CLICKED);
        CHECK(helper.click_count == 1);
        CHECK(helper.last_code == LV_EVENT_CLICKED);
    }

    SUBCASE("member fn with lv_event_t*") {
        auto btn = lv::Button::create(lv.screen());
        btn.on<&EventTestHelper::on_click_raw>(LV_EVENT_CLICKED, &helper);
        btn.send_event(LV_EVENT_CLICKED);
        CHECK(helper.click_count == 1);
    }

    SUBCASE("member fn with void()") {
        auto btn = lv::Button::create(lv.screen());
        btn.on<&EventTestHelper::on_click_simple>(LV_EVENT_CLICKED, &helper);
        btn.send_event(LV_EVENT_CLICKED);
        CHECK(helper.click_count == 1);
    }
}

TEST_CASE("Event: on_click/on_value_changed convenience") {
    LvglFixture lv;

    SUBCASE("on_click fires") {
        auto btn = lv::Button::create(lv.screen());
        int result = 0;
        btn.on_raw(LV_EVENT_CLICKED, [](lv_event_t* e) {
            lv::Event evt(e);
            *evt.user_data_as<int>() = 42;
        }, &result);
        btn.send_event(LV_EVENT_CLICKED);
        CHECK(result == 42);
    }

    SUBCASE("on_value_changed fires") {
        auto slider = lv::Slider::create(lv.screen());
        int result = 0;
        slider.on_raw(LV_EVENT_VALUE_CHANGED, [](lv_event_t* e) {
            lv::Event evt(e);
            *evt.user_data_as<int>() = 99;
        }, &result);
        slider.send_event(LV_EVENT_VALUE_CHANGED);
        CHECK(result == 99);
    }
}

TEST_CASE("Event: target matches widget") {
    LvglFixture lv;
    auto btn = lv::Button::create(lv.screen());
    bool target_matched = false;

    btn.on_raw(LV_EVENT_CLICKED, [](lv_event_t* e) {
        lv::Event evt(e);
        *evt.user_data_as<bool>() = (evt.target().get() == evt.current_target().get());
    }, &target_matched);

    btn.send_event(LV_EVENT_CLICKED);
    CHECK(target_matched);
}

// ============================================================
// Phase 3 — Widget creation
// ============================================================

#if LV_USE_LABEL
TEST_CASE("Label widget") {
    LvglFixture lv;

    SUBCASE("text/get_text") {
        auto label = lv::Label::create(lv.screen());
        label.text("Hello World");
        CHECK(std::string(label.get_text()) == "Hello World");
    }

    SUBCASE("text_static") {
        auto label = lv::Label::create(lv.screen());
        static const char* txt = "Static Text";
        label.text_static(txt);
        CHECK(std::string(label.get_text()) == "Static Text");
    }

    SUBCASE("text_fmt") {
        auto label = lv::Label::create(lv.screen());
        label.text_fmt("Value: %d", 42);
        CHECK(std::string(label.get_text()) == "Value: 42");
    }

    SUBCASE("long_mode") {
        auto label = lv::Label::create(lv.screen());
        label.text("test").text_wrap();
        CHECK(label.get() != nullptr);
    }
}
#endif

#if LV_USE_BUTTON
TEST_CASE("Button widget") {
    LvglFixture lv;

#if LV_USE_LABEL
    SUBCASE("text creates child label") {
        auto btn = lv::Button::create(lv.screen());
        btn.text("Click");
        CHECK(btn.get_label().get() != nullptr);
        CHECK(std::string(btn.get_label().get_text()) == "Click");
    }
#endif

    SUBCASE("checkable/toggle") {
        auto btn = lv::Button::create(lv.screen());
        btn.checkable();
        CHECK(btn.has_flag(LV_OBJ_FLAG_CHECKABLE));

        CHECK_FALSE(btn.checked());
        btn.toggle();
        CHECK(btn.checked());
        btn.toggle();
        CHECK_FALSE(btn.checked());
        btn.checked(true);
        CHECK(btn.checked());
    }

    SUBCASE("disabled/enabled") {
        auto btn = lv::Button::create(lv.screen());
        btn.disabled();
        CHECK(btn.has_state(LV_STATE_DISABLED));
        btn.enabled();
        CHECK_FALSE(btn.has_state(LV_STATE_DISABLED));
    }
}
#endif

#if LV_USE_SLIDER
TEST_CASE("Slider widget") {
    LvglFixture lv;

    SUBCASE("value") {
        auto slider = lv::Slider::create(lv.screen());
        slider.value(75);
        CHECK(slider.value() == 75);
    }

    SUBCASE("range") {
        auto slider = lv::Slider::create(lv.screen());
        slider.range(10, 200);
        CHECK(slider.min() == 10);
        CHECK(slider.max() == 200);
    }

    SUBCASE("mode symmetrical") {
        auto slider = lv::Slider::create(lv.screen());
        slider.mode_symmetrical();
        slider.range(-50, 50);
        slider.value(25);
        CHECK(slider.value() == 25);
    }

    SUBCASE("mode range") {
        auto slider = lv::Slider::create(lv.screen());
        slider.mode_range();
        // Must set main value before left_value — LVGL clamps left ≤ value
        slider.value(80);
        slider.left_value(20);
        CHECK(slider.left_value() == 20);
        CHECK(slider.value() == 80);
    }
}
#endif

#if LV_USE_SWITCH
TEST_CASE("Switch widget") {
    LvglFixture lv;

    SUBCASE("on/off/toggle") {
        auto sw = lv::Switch::create(lv.screen());
        CHECK_FALSE(sw.is_on());
        sw.on();
        CHECK(sw.is_on());
        sw.off();
        CHECK_FALSE(sw.is_on());
        sw.toggle();
        CHECK(sw.is_on());
        sw.toggle();
        CHECK_FALSE(sw.is_on());
    }

    SUBCASE("orientation") {
        auto sw = lv::Switch::create(lv.screen());
        sw.horizontal();
        CHECK(sw.get_orientation() == LV_SWITCH_ORIENTATION_HORIZONTAL);
        sw.vertical();
        CHECK(sw.get_orientation() == LV_SWITCH_ORIENTATION_VERTICAL);
        sw.orientation_auto();
        CHECK(sw.get_orientation() == LV_SWITCH_ORIENTATION_AUTO);
    }
}
#endif

#if LV_USE_CHECKBOX
TEST_CASE("Checkbox widget") {
    LvglFixture lv;

    SUBCASE("text/get_text") {
        auto cb = lv::Checkbox::create(lv.screen());
        cb.text("Accept");
        CHECK(std::string(cb.get_text()) == "Accept");
    }

    SUBCASE("checked/unchecked/toggle") {
        auto cb = lv::Checkbox::create(lv.screen());
        CHECK_FALSE(cb.is_checked());
        cb.checked();
        CHECK(cb.is_checked());
        cb.unchecked();
        CHECK_FALSE(cb.is_checked());
        cb.toggle();
        CHECK(cb.is_checked());
    }
}
#endif

#if LV_USE_DROPDOWN
TEST_CASE("Dropdown widget") {
    LvglFixture lv;

    SUBCASE("options/count") {
        auto dd = lv::Dropdown::create(lv.screen());
        dd.options("Alpha\nBeta\nGamma");
        CHECK(dd.option_count() == 3);
    }

    SUBCASE("selected") {
        auto dd = lv::Dropdown::create(lv.screen());
        dd.options("A\nB\nC");
        dd.selected(2);
        CHECK(dd.selected() == 2);
    }

    SUBCASE("add/clear") {
        auto dd = lv::Dropdown::create(lv.screen());
        dd.clear_options();
        CHECK(dd.option_count() == 0);
        dd.add_option("First");
        dd.add_option("Second");
        CHECK(dd.option_count() == 2);
    }

    SUBCASE("open/close") {
        auto dd = lv::Dropdown::create(lv.screen());
        dd.options("A\nB");
        dd.open();
        CHECK(dd.is_open());
        dd.close();
        CHECK_FALSE(dd.is_open());
    }
}
#endif

#if LV_USE_ARC
TEST_CASE("Arc widget") {
    LvglFixture lv;

    SUBCASE("value/range") {
        auto arc = lv::Arc::create(lv.screen());
        arc.range(0, 200);
        arc.value(150);
        CHECK(arc.value() == 150);
        CHECK(arc.min_value() == 0);
        CHECK(arc.max_value() == 200);
    }

    SUBCASE("mode") {
        auto arc = lv::Arc::create(lv.screen());
        arc.mode_normal();
        CHECK(arc.get_mode() == LV_ARC_MODE_NORMAL);
        arc.mode_reverse();
        CHECK(arc.get_mode() == LV_ARC_MODE_REVERSE);
        arc.mode_symmetrical();
        CHECK(arc.get_mode() == LV_ARC_MODE_SYMMETRICAL);
    }

    SUBCASE("rotation") {
        auto arc = lv::Arc::create(lv.screen());
        arc.rotation(90);
        CHECK(arc.rotation() == 90);
    }
}
#endif

#if LV_USE_BAR
TEST_CASE("Bar widget") {
    LvglFixture lv;

    SUBCASE("value") {
        auto bar = lv::Bar::create(lv.screen());
        bar.value(60);
        CHECK(bar.value() == 60);
    }

    SUBCASE("range") {
        auto bar = lv::Bar::create(lv.screen());
        bar.range(10, 500);
        CHECK(bar.min_value() == 10);
        CHECK(bar.max_value() == 500);
    }

    SUBCASE("mode") {
        auto bar = lv::Bar::create(lv.screen());
        bar.mode_normal();
        CHECK(bar.get_mode() == LV_BAR_MODE_NORMAL);
        bar.mode_symmetrical();
        CHECK(bar.get_mode() == LV_BAR_MODE_SYMMETRICAL);
        bar.mode_range();
        CHECK(bar.get_mode() == LV_BAR_MODE_RANGE);
    }
}
#endif

#if LV_USE_LIST
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations" // deprecated as LVGL 9.6's widget is
TEST_CASE("List widget") {
    LvglFixture lv;

    SUBCASE("add_text") {
        auto list = lv::List::create(lv.screen());
        auto text_item = list.add_text("Header");
        CHECK(text_item.get() != nullptr);
    }

    SUBCASE("add_button and button_text") {
        auto list = lv::List::create(lv.screen());
        auto btn = list.add_button("Item 1");
        CHECK(btn.get() != nullptr);
        CHECK(std::string(lv::List::button_text(btn.get())) == "Item 1");
    }
}
#pragma GCC diagnostic pop
#endif

#if LV_USE_TABVIEW
TEST_CASE("Tabview widget") {
    LvglFixture lv;

    SUBCASE("add_tab/count") {
        auto tv = lv::Tabview::create(lv.screen());
        auto tab1 = tv.add_tab("Tab 1");
        auto tab2 = tv.add_tab("Tab 2");
        CHECK(tv.tab_count() == 2);
        CHECK(tab1.get() != nullptr);
        CHECK(tab2.get() != nullptr);
    }

    SUBCASE("active tab") {
        auto tv = lv::Tabview::create(lv.screen());
        (void)tv.add_tab("A");
        (void)tv.add_tab("B");
        (void)tv.add_tab("C");
        tv.active(1);
        CHECK(tv.active() == 1);
        tv.active(2);
        CHECK(tv.active() == 2);
    }

    SUBCASE("tab_bar/content access") {
        auto tv = lv::Tabview::create(lv.screen());
        (void)tv.add_tab("Tab");
        CHECK(tv.tab_bar().get() != nullptr);
        CHECK(tv.content().get() != nullptr);
    }
}
#endif

#if LV_USE_MSGBOX
TEST_CASE("Msgbox widget") {
    LvglFixture lv;

    SUBCASE("add_title/text/footer_button") {
        auto mb = lv::Msgbox::create(lv.screen());
        auto title = mb.add_title("Alert");
        auto text = mb.add_text("Something happened");
        auto btn = mb.add_footer_button("OK");
        CHECK(title.get() != nullptr);
        CHECK(text.get() != nullptr);
        CHECK(btn.get() != nullptr);
    }

    SUBCASE("header/footer/content") {
        auto mb = lv::Msgbox::create(lv.screen());
        (void)mb.add_title("Title");
        (void)mb.add_text("Body");
        (void)mb.add_footer_button("OK");
        CHECK(mb.header().get() != nullptr);
        CHECK(mb.footer().get() != nullptr);
        CHECK(mb.content().get() != nullptr);
    }
}
#endif

#if LV_USE_TILEVIEW
TEST_CASE("Tileview widget") {
    LvglFixture lv;

    SUBCASE("add_tile") {
        auto tv = lv::Tileview::create(lv.screen());
        auto tile0 = tv.add_tile(0, 0, LV_DIR_RIGHT);
        auto tile1 = tv.add_tile(1, 0, LV_DIR_LEFT);
        CHECK(tile0.get() != nullptr);
        CHECK(tile1.get() != nullptr);
    }

    SUBCASE("active_tile") {
        auto tv = lv::Tileview::create(lv.screen()).size(200, 200);
        auto tile0 = tv.add_tile(0, 0, LV_DIR_RIGHT);
        (void)tv.add_tile(1, 0, LV_DIR_LEFT);
        // Set the active tile explicitly
        tv.active_tile(tile0.get());
        lv.update_layout();
        auto active = tv.active_tile();
        CHECK(active.get() == tile0.get());
    }
}
#endif

#if LV_USE_WIN
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations" // deprecated as LVGL 9.6's widget is
TEST_CASE("Window widget") {
    LvglFixture lv;

    SUBCASE("header/content") {
        auto win = lv::Window::create(lv.screen());
        CHECK(win.header().get() != nullptr);
        CHECK(win.content().get() != nullptr);
    }

    SUBCASE("add_title") {
        auto win = lv::Window::create(lv.screen());
        auto title = win.add_title("My Window");
        CHECK(title.get() != nullptr);
    }
}
#pragma GCC diagnostic pop
#endif

// ============================================================
// Phase 4 — Layout
// ============================================================

#if LV_USE_FLEX
TEST_CASE("Flex: hbox/vbox") {
    LvglFixture lv;

    SUBCASE("hbox children laid out horizontally") {
        auto row = lv::hbox(lv::ObjectView(lv.screen())).size(200, 50).gap(0).padding(0);
        auto c1 = lv::Box::create(row).size(40, 40);
        auto c2 = lv::Box::create(row).size(40, 40);
        lv.update_layout();

        lv_area_t a1, a2;
        c1.get_coords(&a1);
        c2.get_coords(&a2);
        // c2 should be to the right of c1
        CHECK(a2.x1 >= a1.x2);
    }

    SUBCASE("vbox children laid out vertically") {
        auto col = lv::vbox(lv::ObjectView(lv.screen())).size(100, 200).gap(0).padding(0);
        auto c1 = lv::Box::create(col).size(40, 40);
        auto c2 = lv::Box::create(col).size(40, 40);
        lv.update_layout();

        lv_area_t a1, a2;
        c1.get_coords(&a1);
        c2.get_coords(&a2);
        // c2 should be below c1
        CHECK(a2.y1 >= a1.y2);
    }

    SUBCASE("gap spacing") {
        auto row = lv::hbox(lv::ObjectView(lv.screen())).size(300, 50).gap(20).padding(0);
        auto c1 = lv::Box::create(row).size(40, 40);
        auto c2 = lv::Box::create(row).size(40, 40);
        lv.update_layout();

        lv_area_t a1, a2;
        c1.get_coords(&a1);
        c2.get_coords(&a2);
        int32_t spacing = a2.x1 - a1.x2;
        CHECK(spacing >= 20);
    }

    SUBCASE("grow distribution") {
        auto row = lv::hbox(lv::ObjectView(lv.screen())).size(200, 50).gap(0).padding(0);
        auto c1 = lv::Box::create(row).height(40).grow(1);
        auto c2 = lv::Box::create(row).height(40).grow(1);
        lv.update_layout();

        CHECK(c1.get_width() > 0);
        CHECK(c2.get_width() > 0);
        // Both should get approximately equal width
        int32_t diff = c1.get_width() - c2.get_width();
        CHECK(((diff >= -2) && (diff <= 2)));
    }

    SUBCASE("row_wrap wraps children") {
        auto row = lv::hbox_wrap(lv::ObjectView(lv.screen())).size(100, 200).gap(0).padding(0);
        // 3 children of 40px in 100px container => wrap
        auto c1 = lv::Box::create(row).size(40, 40);
        auto c2 = lv::Box::create(row).size(40, 40);
        auto c3 = lv::Box::create(row).size(40, 40);
        lv.update_layout();

        lv_area_t a1, a3;
        c1.get_coords(&a1);
        c3.get_coords(&a3);
        // c3 should have wrapped to next line
        CHECK(a3.y1 >= a1.y2);
        (void)c2;
    }
}
#endif

#if LV_USE_GRID
TEST_CASE("Grid extended") {
    LvglFixture lv;

    SUBCASE("grid factory, col_span, gap") {
        static const int32_t col_dsc[] = {80, 80, 80, LV_GRID_TEMPLATE_LAST};
        static const int32_t row_dsc[] = {40, 40, LV_GRID_TEMPLATE_LAST};

        auto grid = lv::Box::create(lv.screen());
        grid.grid_dsc(col_dsc, row_dsc).size(300, 120);

        // Child spanning 2 columns
        auto child = lv::Box::create(grid);
        child.grid_cell(LV_GRID_ALIGN_STRETCH, 0, 2,
                        LV_GRID_ALIGN_STRETCH, 0, 1);

        lv.update_layout();
        CHECK(child.get_width() > 80); // Should span 2 columns
    }
}
#endif

// ============================================================
// Phase 5 — Style & Animation
// ============================================================

TEST_CASE("Style RAII") {
    LvglFixture lv;

    SUBCASE("create, set properties, apply to widget, verify") {
        lv::Style style;
        style.bg_opa(LV_OPA_COVER).radius(10).pad_all(5);

        auto box = lv::Box::create(lv.screen());
        box.add_style(style.get());

        CHECK(box.get_bg_opa() == LV_OPA_COVER);
        CHECK(box.get_radius() == 10);
        CHECK(box.get_pad_top() == 5);
    }

    SUBCASE("move semantics") {
        lv::Style a;
        a.bg_opa(LV_OPA_80);

        lv::Style b(std::move(a));
        auto box = lv::Box::create(lv.screen());
        box.add_style(b.get());
        CHECK(box.get_bg_opa() == LV_OPA_80);
    }

    SUBCASE("reset clears") {
        lv::Style style;
        style.bg_opa(LV_OPA_COVER);
        style.reset();

        auto box = lv::Box::create(lv.screen());
        box.add_style(style.get());
        // After reset, the style should not affect the widget's default values
        // (bg_opa won't be LV_OPA_COVER since the style was reset)
        CHECK(box.get() != nullptr);
    }
}

TEST_CASE("Anim builder") {
    LvglFixture lv;

    SUBCASE("builder pattern with values, duration, path, start") {
        auto box = lv::Box::create(lv.screen()).size(50, 50);

        auto* a = lv::Anim()
            .exec_translate_x(box)
            .values(0, 100)
            .duration(500)
            .linear()
            .start();
        CHECK(a != nullptr);

        lv::anim_delete(box);
    }

    SUBCASE("anim helpers") {
        auto box = lv::Box::create(lv.screen()).size(50, 50);
        auto* a = lv::anim_x(box, 0, 100).duration(200).linear().start();
        CHECK(a != nullptr);
        lv::anim_delete(box);
    }

    SUBCASE("exec_opa with tick-forward") {
        auto box = lv::Box::create(lv.screen()).size(50, 50);
        lv::Anim()
            .exec_opa(box)
            .values(0, 255)
            .duration(100)
            .linear()
            .start();

        // Advance time
        lv::tick_inc(110);
        lv::timer_handler();

        // After full duration, opa should be at end value
        CHECK(box.get_opa() >= 200); // Allow some tolerance

        lv::anim_delete(box);
    }
}

// ============================================================
// Phase 6 — Display, Screen, Navigator
// ============================================================

TEST_CASE("Display") {
    LvglFixture lv;

    SUBCASE("get_default, width/height match fixture") {
        auto disp = lv::Display::get_default();
        CHECK(disp.get() != nullptr);
        CHECK(disp.width() == DISP_W);
        CHECK(disp.height() == DISP_H);
    }

    SUBCASE("screen_active") {
        auto disp = lv::Display::get_default();
        auto scr = disp.screen_active();
        CHECK(scr.get() == lv.screen());
    }

    SUBCASE("layer_top/sys") {
        auto disp = lv::Display::get_default();
        CHECK(disp.layer_top().get() != nullptr);
        CHECK(disp.layer_sys().get() != nullptr);
    }

    SUBCASE("display_width/display_height helpers") {
        CHECK(lv::display_width() == DISP_W);
        CHECK(lv::display_height() == DISP_H);
    }

    SUBCASE("layer helpers") {
        CHECK(lv::layer_top().get() != nullptr);
        CHECK(lv::layer_sys().get() != nullptr);
    }
}

TEST_CASE("Screen create/load/is_active") {
    LvglFixture lv;
    auto original = lv::screen_active();

    SUBCASE("Screen creation and load") {
        lv::Screen scr;
        CHECK(scr.get() != nullptr);
        CHECK_FALSE(scr.is_active());
        scr.load();
        CHECK(scr.is_active());
        // Restore
        lv::screen_load(original);
    }

    SUBCASE("screen_active returns wrapper") {
        auto active = lv::screen_active();
        CHECK(active.get() == original.get());
        CHECK(active.is_active());
    }

    SUBCASE("screen_create helper") {
        auto scr = lv::screen_create();
        CHECK(scr.get() != nullptr);
        lv::ObjectView(scr).del();
    }
}

TEST_CASE("Navigator") {
    LvglFixture lv;
    auto original = lv::screen_active();

    SUBCASE("push/depth/can_back") {
        lv::Navigator nav;
        lv::Screen s1;
        lv::Screen s2;

        CHECK(nav.depth() == 0);
        CHECK_FALSE(nav.can_back());

        nav.push(s1);
        CHECK(nav.depth() == 1);
        CHECK_FALSE(nav.can_back());
        CHECK(nav.current().get() == s1.get());

        nav.push(s2);
        CHECK(nav.depth() == 2);
        CHECK(nav.can_back());
        CHECK(nav.current().get() == s2.get());

        lv::screen_load(original);
    }

    SUBCASE("back") {
        lv::Navigator nav;
        lv::Screen s1;
        lv::Screen s2;

        nav.push(s1);
        nav.push(s2);
        CHECK(nav.depth() == 2);

        bool went_back = nav.back(0);
        CHECK(went_back);
        CHECK(nav.depth() == 1);
        CHECK(nav.current().get() == s1.get());

        went_back = nav.back(0);
        CHECK_FALSE(went_back); // can't go back from root

        lv::screen_load(original);
    }

    SUBCASE("set_root") {
        lv::Navigator nav;
        lv::Screen s1;
        lv::Screen s2;

        nav.push(s1);
        nav.push(s2);

        lv::Screen s3;
        nav.set_root(s3);
        CHECK(nav.depth() == 1);
        CHECK(nav.current().get() == s3.get());
        CHECK_FALSE(nav.can_back());

        lv::screen_load(original);
    }
}

// ============================================================
// Type identification
// ============================================================

// Compile-time contract: which wrapper families participate in is<T>().
//
// Positive cases — representative coverage across wrapper families.
// If you add a new widget wrapper that should support is<T>()/as<T>(),
// add a line here so the contract stays visible.
static_assert(lv::detail::has_lv_class<lv::Button>);     // plain widget
static_assert(lv::detail::has_lv_class<lv::Label>);      // plain widget
static_assert(lv::detail::has_lv_class<lv::Slider>);     // plain widget
static_assert(lv::detail::has_lv_class<lv::Arc>);        // specialised widget
static_assert(lv::detail::has_lv_class<lv::Chart>);      // data widget
static_assert(lv::detail::has_lv_class<lv::Textarea>);   // interactive
static_assert(lv::detail::has_lv_class<lv::Box>);        // generic container
#if LV_USE_3DTEXTURE
static_assert(lv::detail::has_lv_class<lv::Texture3D>);  // specialty widget
#endif
#if LV_USE_GIF
static_assert(lv::detail::has_lv_class<lv::GIF>);        // lib-backed
#endif
#if LV_USE_QRCODE
static_assert(lv::detail::has_lv_class<lv::QRCode>);     // lib-backed
#endif
#if LV_USE_BARCODE
static_assert(lv::detail::has_lv_class<lv::Barcode>);    // lib-backed
#endif

// Negative cases — facades over lv_obj_class or layouts. Calling
// is<Screen>(), is<Flex>(), etc. must fail to compile with a clear
// constraint error, directing the user to a semantically appropriate
// check instead (parent()==nullptr, get_layout(), etc.).
static_assert(!lv::detail::has_lv_class<lv::Screen>);
static_assert(!lv::detail::has_lv_class<lv::Flex>);
static_assert(!lv::detail::has_lv_class<lv::Grid>);

// Negative cases — LVGL builds these class pointers privately (no
// `extern` declaration), so the C++ wrapper cannot legitimately
// reference them. Do NOT manufacture a fake class_ptr() for these.
#if LV_USE_LOTTIE
static_assert(!lv::detail::has_lv_class<lv::Lottie>);
#endif
#if LV_USE_GLTF
static_assert(!lv::detail::has_lv_class<lv::GLTF>);
#endif

TEST_CASE("Type check: is<T>() / as<T>() / check_type / has_class") {
    LvglFixture lv;
    auto parent = lv::ref(lv.screen());

    auto btn = lv::Button::create(parent);
    auto lbl = lv::Label::create(parent);

    SUBCASE("is<T>() matches exact widget class") {
        // Round-trip through an untyped ObjectRef to simulate a real lookup
        lv::ObjectRef ref_btn(btn.get());
        CHECK(ref_btn.is<lv::Button>());
        CHECK_FALSE(ref_btn.is<lv::Label>());
        CHECK_FALSE(ref_btn.is<lv::Box>());

        lv::ObjectRef ref_lbl(lbl.get());
        CHECK(ref_lbl.is<lv::Label>());
        CHECK_FALSE(ref_lbl.is<lv::Button>());
    }

    SUBCASE("class_ptr() returns the LVGL class") {
        CHECK(lv::Button::class_ptr() == &lv_button_class);
        CHECK(lv::Label::class_ptr() == &lv_label_class);
        CHECK(lv::Box::class_ptr() == &lv_obj_class);
    }

    SUBCASE("check_type() compares raw class pointer") {
        CHECK(btn.check_type(&lv_button_class));
        CHECK_FALSE(btn.check_type(&lv_label_class));
    }

    SUBCASE("has_class() includes inheritance (Box is lv_obj)") {
        // All widgets inherit from lv_obj_class, so has_class on &lv_obj_class
        // should succeed for every widget.
        CHECK(btn.has_class(&lv_obj_class));
        CHECK(lbl.has_class(&lv_obj_class));
    }

    SUBCASE("inherits_from<Box>() — all widgets inherit lv_obj") {
        CHECK(lv::ObjectRef(btn.get()).inherits_from<lv::Box>());
        CHECK(lv::ObjectRef(lbl.get()).inherits_from<lv::Box>());
    }

    SUBCASE("as<T>() round-trips successfully") {
        lv::ObjectRef generic(btn.get());
        auto recovered = generic.as<lv::Button>();
        CHECK(recovered);
        CHECK(recovered.get() == btn.get());
    }

    SUBCASE("as<T>() returns null on mismatch") {
        lv::ObjectRef generic(btn.get());
        auto wrong = generic.as<lv::Label>();
        CHECK_FALSE(wrong); // T(wrap, nullptr) -> null
        CHECK(wrong.get() == nullptr);
    }

    SUBCASE("as<T>() mismatch does not create new LVGL objects") {
        // Regression: previously `T()` was used on mismatch, which for
        // types like Screen would have allocated via lv_obj_create().
        // Screen doesn't satisfy has_lv_class (it's a facade over
        // lv_obj_class), so it can't be the target — but we still
        // verify the general invariant here: mismatching to Label
        // must not allocate.
        const uint32_t before = lv::ref(lv.screen()).child_count();
        lv::ObjectRef generic(btn.get());
        (void) generic.as<lv::Label>();
        const uint32_t after = lv::ref(lv.screen()).child_count();
        CHECK(before == after);
    }
}

// ============================================================
// Style transitions
// ============================================================

TEST_CASE("TransitionDsc + Style::transition") {
    LvglFixture lv;
    auto parent = lv::ref(lv.screen());
    auto btn = lv::Button::create(parent);

    // Animate bg_color and radius over 300ms, 10ms delay
    static const lv::TransitionDsc trans(
        { LV_STYLE_BG_COLOR, LV_STYLE_RADIUS },
        300, 10);

    SUBCASE("TransitionDsc exposes a valid pointer") {
        CHECK(trans.get() != nullptr);
    }

    SUBCASE("Style::transition attaches descriptor") {
        lv::Style s;
        s.bg_color(lv::rgb(0x123456)).transition(trans);
        // Style::transition is a fluent setter: the style has the transition
        // pointer stored internally. Attaching it to an object is the way to
        // verify end-to-end.
        btn.add_style(s);
        // No crash + layout still works
        lv::ref(lv.screen()).update_layout();
    }

    SUBCASE("StyleMixin::transition on object directly") {
        btn.transition(trans).bg_color(lv::rgb(0xAABBCC));
        lv::ref(lv.screen()).update_layout();
    }
}

// ============================================================
// Math helpers
// ============================================================

TEST_CASE("lv::math helpers") {
    SUBCASE("map linearly interpolates") {
        CHECK(lv::math::map(50, 0, 100, 0, 200) == 100);
        CHECK(lv::math::map(0,  0, 100, 10, 20) == 10);
        CHECK(lv::math::map(100, 0, 100, 10, 20) == 20);
    }

    SUBCASE("pow returns integer powers") {
        CHECK(lv::math::pow(2, 10) == 1024);
        CHECK(lv::math::pow(3, 4) == 81);
    }

    SUBCASE("rand stays within bounds") {
        lv::math::rand_seed(42);
        for (int i = 0; i < 50; ++i) {
            auto r = lv::math::rand(10, 20);
            CHECK(r >= 10);
            CHECK(r <= 20);
        }
    }

    SUBCASE("trigo_sin/cos are scaled to trigo_sin_max") {
        // sin(0) == 0, sin(90) == +max, cos(90) == 0
        CHECK(lv::math::trigo_sin(0) == 0);
        CHECK(lv::math::trigo_sin(90) == lv::math::trigo_sin_max);
        CHECK(lv::math::trigo_cos(90) == 0);
        CHECK(lv::math::trigo_cos(0) == lv::math::trigo_sin_max);
    }
}

// ============================================================
// Palette helpers
// ============================================================

TEST_CASE("lv::palette returns Material palette colors") {
    auto red      = lv::palette::main(LV_PALETTE_RED);
    auto red_light = lv::palette::lighten(LV_PALETTE_RED, 3);
    auto red_dark  = lv::palette::darken(LV_PALETTE_RED, 3);

    // lighten/darken should produce different colors than main
    CHECK(lv::color_to_u32(red) != lv::color_to_u32(red_light));
    CHECK(lv::color_to_u32(red) != lv::color_to_u32(red_dark));
    // and lighten ≠ darken
    CHECK(lv::color_to_u32(red_light) != lv::color_to_u32(red_dark));
}

// ============================================================
// Event, group, font and style accessors
// ============================================================

TEST_CASE("Event::key and Event::rotary_diff read the event's parameter") {
    LvglFixture lv;
    static uint32_t key  = 0;
    static int32_t  diff = 0;
    key = diff = 0;
    auto obj   = lv::ref(lv_obj_create(lv.screen()));
    obj.on(LV_EVENT_KEY, [](lv::Event e) { key = e.key(); });
    obj.on(LV_EVENT_ROTARY, [](lv::Event e) { diff = e.rotary_diff(); });
    uint32_t sent_key  = LV_KEY_ENTER;
    int32_t  sent_diff = -3;
    obj.send_event(LV_EVENT_KEY, &sent_key);
    obj.send_event(LV_EVENT_ROTARY, &sent_diff);
    CHECK(key == LV_KEY_ENTER);
    CHECK(diff == -3);
}

TEST_CASE("Event::layer is the layer a draw event draws into") {
    LvglFixture lv;
    static lv_layer_t* layer = nullptr;
    layer = nullptr;
    auto obj  = lv::ref(lv_obj_create(lv.screen()));
    obj.on(LV_EVENT_DRAW_MAIN, [](lv::Event e) { layer = e.layer(); });
    lv::Display(s_disp).refresh_now();
    CHECK(layer != nullptr);
}

TEST_CASE("Group::existing_count and Group::existing list the groups that exist") {
    LvglFixture lv;
    const uint32_t before = lv::Group::existing_count();
    {
        lv::Group group;
        CHECK(lv::Group::existing_count() == before + 1);
        bool found = false;
        for (uint32_t i = 0; i < lv::Group::existing_count(); ++i)
            found = found || lv::Group::existing(i) == group.get();
        CHECK(found);
        CHECK(lv::Group::existing(lv::Group::existing_count()) == nullptr);
    }
    CHECK(lv::Group::existing_count() == before);
}

TEST_CASE("Font::glyph_dsc finds the font's glyphs and only those") {
    lv_font_glyph_dsc_t glyph{};
    CHECK(lv::fonts::montserrat_14.glyph_dsc(glyph, 'A'));
    CHECK(glyph.adv_w > 0);
    CHECK_FALSE(lv::fonts::montserrat_14.glyph_dsc(glyph, 0x4E00)); // not in Montserrat
}

TEST_CASE("Style::report_change restyles the objects using the style, report_all_changed every object") {
    LvglFixture lv;
    static int changed_a = 0, changed_b = 0;
    changed_a = changed_b = 0;
    static lv::Style style;
    style.reset().bg_opa(LV_OPA_50);
    auto a = lv::ref(lv_obj_create(lv.screen()));
    auto b = lv::ref(lv_obj_create(lv.screen()));
    a.add_style(style.get());
    a.on(LV_EVENT_STYLE_CHANGED, [](lv::Event) { ++changed_a; });
    b.on(LV_EVENT_STYLE_CHANGED, [](lv::Event) { ++changed_b; });
    style.report_change();
    CHECK(changed_a == 1);
    CHECK(changed_b == 0);
    lv::Style::report_all_changed();
    CHECK(changed_a > 1); // every object, each of its parts
    CHECK(changed_b > 0);
    a.remove_style(style.get());
}

// ============================================================
// Non-owning handles: TimerRef, GroupRef, StyleRef
// ============================================================

namespace {
bool timer_exists(lv_timer_t* timer) {
    for (lv_timer_t* t = lv_timer_get_next(nullptr); t; t = lv_timer_get_next(t))
        if (t == timer)
            return true;
    return false;
}
template<typename T> concept has_del = requires(T t) { t.del(); };
template<typename T> concept has_set_auto_delete = requires(T t) { t.set_auto_delete(true); };
} // namespace

// A borrowed handle may point at what an owner still holds: deleting is the owner's.
static_assert(!has_del<lv::TimerRef>, "TimerRef must not delete a timer it borrows");
static_assert(!has_del<lv::GroupRef>, "GroupRef must not delete a group it borrows");
static_assert(!has_set_auto_delete<lv::TimerRef>, "TimerRef must not let LVGL delete a timer an owner holds");
static_assert(has_del<lv::Timer>, "the owning Timer deletes its timer");

TEST_CASE("TimerRef sets a repeat count on a timer it does not own; LVGL deletes a released one") {
    LvglFixture lv;
    static int runs = 0;
    runs = 0;
    lv_timer_t* raw = lv::Timer([](lv_timer_t*) { ++runs; }, 0, nullptr).release(); // auto-delete back on
    lv::timer_ref(raw).set_repeat_count(1);
    lv::timer_handler();
    lv::timer_handler();
    CHECK(runs == 1);
    CHECK_FALSE(timer_exists(raw)); // repeat 1: ran once, then LVGL deleted it
    lv_timer_t* other = lv::Timer([](lv_timer_t*) { ++runs; }, 1000, nullptr).release();
    CHECK(timer_exists(other));
    lv_timer_delete(other); // released: deleting it is the caller's
    CHECK_FALSE(timer_exists(other));
}

TEST_CASE("an owning Timer keeps its timer after a finite repeat count, set through a TimerRef too") {
    LvglFixture lv;
    static int runs = 0;
    runs = 0;
    lv_timer_t* raw = nullptr;
    {
        lv::Timer owner([](lv_timer_t*) { ++runs; }, 0, nullptr);
        raw = owner.get();
        lv::timer_ref(owner).set_repeat_count(1); // LVGL would delete it after the run, auto-delete on
        lv::timer_handler();
        lv::timer_handler();
        CHECK(runs == 1);
        CHECK(timer_exists(raw)); // paused, still the owner's
    }
    CHECK_FALSE(timer_exists(raw)); // the owner deleted it, once
}

TEST_CASE("Area and Matrix convert to a copy of their struct, safe from a temporary") {
    const lv_area_t bounds = lv::Area{0, 0, 9, 9};
    CHECK(bounds.x2 == 9);
    const lv_area_t& kept = lv::Area{1, 2, 3, 4}; // a copy, kept alive by the reference
    CHECK(kept.y2 == 4);
    lv::Area named{5, 5, 6, 6};
    CHECK(named.get()->x1 == 5);                  // the held struct itself
    lv::Matrix m;
    const lv_matrix_t& mk = lv::Matrix{};         // a copy too
    CHECK(mk.m[0][0] == m.get()->m[0][0]);
}

TEST_CASE("GroupRef adds and focuses in a group it does not own, which outlives it") {
    LvglFixture lv;
    lv::Group group;
    auto      a = lv::ref(lv_obj_create(lv.screen()));
    auto      b = lv::ref(lv_obj_create(lv.screen()));
    {
        lv::GroupRef ref = lv::group_ref(group.get());
        ref.add_obj(a.get()).add_obj(b.get());
        CHECK(ref.get_obj_count() == 2);
        ref.focus_next();
        CHECK(ref.get_focused() == b.get());
        ref.focus_prev();
        CHECK(ref.get_focused() == a.get());
    }
    CHECK(group.count() == 2); // the handle going did not delete the group
}

TEST_CASE("StyleRef sets properties of a style kept elsewhere, without resetting it") {
    LvglFixture lv;
    static lv_style_t raw;
    lv::style_ref(&raw).init().opa(LV_OPA_50).outline_width(3);
    auto obj = lv::ref(lv_obj_create(lv.screen()));
    obj.add_style(&raw);
    CHECK(lv_obj_get_style_opa(obj.get(), LV_PART_MAIN) == LV_OPA_50);
    CHECK(lv_obj_get_style_outline_width(obj.get(), LV_PART_MAIN) == 3);
    obj.remove_style(&raw);
    lv::style_ref(&raw).reset();
}

TEST_CASE("generated object and event methods: event descriptors, hidden state") {
    LvglFixture lv;
    auto obj = lv::ref(lv_obj_create(lv.screen()));
    const uint32_t before = obj.get_event_count();
    obj.on(LV_EVENT_CLICKED, [](lv::Event) {});
    CHECK(obj.get_event_count() == before + 1);
    CHECK(obj.get_event_dsc(before) != nullptr);
    CHECK_FALSE(obj.is_hidden());
    obj.add_flag(LV_OBJ_FLAG_HIDDEN);
    CHECK(obj.is_hidden());
}

TEST_CASE("obj_create makes a plain object with LVGL's defaults, owned by its parent") {
    LvglFixture lv;
    const uint32_t before = lv::ref(lv.screen()).child_count();
    {
        auto obj = lv::obj_create(lv.screen()).size(40, 30);
        CHECK(obj.get() != nullptr);
        CHECK(obj.check_type(&lv_obj_class));                // a plain lv_obj, no widget class
        CHECK(obj.has_flag(LV_OBJ_FLAG_SCROLLABLE));         // LVGL's default kept (lv::Box clears it)
        CHECK(obj.parent().get() == lv.screen());
        auto child = lv::obj_create(obj);                    // from an ObjectView too
        CHECK(child.parent().get() == obj.get());
        lv.update_layout();
        CHECK(obj.get_width() == 40);
    }
    CHECK(lv::ref(lv.screen()).child_count() == before + 1); // the handle going deleted nothing
    lv::ref(lv.screen()).child(static_cast<int32_t>(before)).del();
}

// ============================================================
// Wrappers of further public LVGL functions
// ============================================================

TEST_CASE("EventDsc reads an object's event callbacks and their user data") {
    LvglFixture lv;
    static int tag = 7;
    auto obj = lv::obj_create(lv.screen());
    auto cb  = +[](lv_event_t*) {};
    obj.on(LV_EVENT_CLICKED, cb, &tag);
    const uint32_t last = obj.get_event_count() - 1;
    lv::EventDsc dsc(obj.get_event_dsc(last));
    REQUIRE(dsc);
    CHECK(dsc.get_cb() == cb);
    CHECK(dsc.get_user_data() == &tag);
    obj.del();
}

TEST_CASE("timer_create makes a timer it does not own, which LVGL deletes after its repeats") {
    LvglFixture lv;
    static int runs = 0;
    runs = 0;
    {
        lv::TimerRef t = lv::timer_create([](lv_timer_t*) { ++runs; }, 0);
        t.set_repeat_count(2);
    } // the handle going deletes nothing
    lv::timer_handler();
    lv::timer_handler();
    lv::timer_handler();
    CHECK(runs == 2);
}

TEST_CASE("indev_search_obj finds the clickable object a press at a point reaches") {
    LvglFixture lv;
    auto a = lv::obj_create(lv.screen()).pos(10, 10).size(50, 50);
    auto b = lv::obj_create(lv.screen()).pos(100, 10).size(50, 50);
    lv.update_layout();
    CHECK(lv::indev_search_obj(lv::ref(lv.screen()), {30, 30}) == a.get());
    CHECK(lv::indev_search_obj(lv::ref(lv.screen()), {120, 30}) == b.get());
    CHECK(lv::indev_search_obj(a, {120, 30}) == nullptr); // not under a
    a.del();
    b.del();
}

TEST_CASE("small helpers: class_of, selector parts, ticks, initialised") {
    LvglFixture lv;
    auto obj = lv::obj_create(lv.screen());
    const lv_obj_t* readonly = obj.get();
    CHECK(lv::class_of(readonly) == &lv_obj_class);
    const lv_style_selector_t sel = static_cast<lv_style_selector_t>(LV_PART_INDICATOR) | LV_STATE_PRESSED;
    CHECK(lv::selector_part(sel) == LV_PART_INDICATOR);
    CHECK(lv::selector_state(sel) == LV_STATE_PRESSED);
    const uint32_t t0 = lv::tick_get();
    lv::tick_inc(25);
    CHECK(lv::tick_elaps(t0) >= 25);
    CHECK(lv::is_initialized());
    obj.del();
}

TEST_CASE("lv::Area and lv::Matrix hold LVGL's structs, with its functions as methods") {
    lv::Area a{10, 20, 59, 49};
    CHECK(a.get_width() == 50);
    CHECK(a.get_height() == 30);
    a.move(5, 0).set_width(10);
    const lv_area_t& raw = a;
    CHECK(raw.x1 == 15);
    CHECK(raw.x2 == 24);
    lv::Area from_raw = lv::area(0, 0, 9, 9);   // from a plain lv_area_t
    CHECK(from_raw.get_size() == 100);
    static_assert(sizeof(lv::Area) == sizeof(lv_area_t));

    lv::Matrix m;                                // the identity
    CHECK(m.is_identity());
    m.translate(5, 0);
    CHECK_FALSE(m.is_identity());
    CHECK(m.is_identity_or_translation());
}

TEST_CASE("draw::line takes LVGL's own descriptor") {
    // Compile check of the overload: a layer is only available while drawing.
    void (*from_dsc)(lv_layer_t*, const lv_draw_line_dsc_t&) = &lv::draw::line;
    CHECK(from_dsc != nullptr);
}

TEST_CASE("Timer::release() turns auto-delete on only for a timer it owned, and only once") {
    LvglFixture lv;
    static int runs = 0;
    runs = 0;
    lv::Timer owner([](lv_timer_t*) { ++runs; }, 0, nullptr);
    {
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif
        lv::Timer borrowed(owner.get()); // the deprecated non-owning constructor
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif
        (void)borrowed.release();        // must leave owner's timer alone
        (void)borrowed.release();
    }
    lv::timer_ref(owner).set_repeat_count(1);
    lv::timer_handler();
    lv::timer_handler();
    CHECK(runs == 1);
    CHECK(timer_exists(owner.get())); // still the owner's: LVGL did not delete it

    lv_timer_t* raw = owner.release(); // the owner's first release turns it on
    (void)owner.release();             // a second one leaves it alone
    CHECK(timer_exists(raw));          // paused, its count spent: delete it here
    lv_timer_delete(raw);
}

// ============================================================
// Lifetimes: components, guards, loop waits, lines, Object::reset
// ============================================================

namespace {
int g_unmounts = 0;

struct Panel : lv::Component<Panel> {
    std::string name{"a panel whose name is long enough to live on the heap"};
    lv::ObjectView build(lv::ObjectView parent) { return lv::obj_create(parent); }
    void on_unmount() { ++g_unmounts; name += "!"; } // uses a member: only while alive
};

struct PanelUnmountsItself : lv::Component<PanelUnmountsItself> {
    std::string name{"another panel whose name is long enough to live on the heap"};
    lv::ObjectView build(lv::ObjectView parent) { return lv::obj_create(parent); }
    void on_unmount() { ++g_unmounts; name += "!"; }
    ~PanelUnmountsItself() { unmount(); } // members alive: the hook may run here
};

struct Page : lv::ScreenComponent<Page> {
    std::string name{"a page whose name is long enough to live on the heap too"};
    lv::ObjectView build(lv::ObjectView parent) { return lv::obj_create(parent); }
    void on_unmount() { ++g_unmounts; name += "!"; }
};
} // namespace

TEST_CASE("a component's destructor deletes its root without calling on_unmount on destroyed members") {
    LvglFixture lv;
    g_unmounts = 0;
    const uint32_t before = lv::ref(lv.screen()).child_count();
    {
        Panel panel;
        panel.mount(lv::ref(lv.screen()));
        CHECK(lv::ref(lv.screen()).child_count() == before + 1);
    }
    CHECK(g_unmounts == 0);                                  // no hook from ~Component
    CHECK(lv::ref(lv.screen()).child_count() == before);     // the root is gone
    {
        Panel panel;
        panel.mount(lv::ref(lv.screen()));
        panel.unmount();                                     // explicit: the hook runs
    }
    CHECK(g_unmounts == 1);
    { PanelUnmountsItself panel; panel.mount(lv::ref(lv.screen())); }
    CHECK(g_unmounts == 2);                                  // from the derived destructor
    { Page page; (void)page.mount_screen(); }
    CHECK(g_unmounts == 2);                                  // none from ~ScreenComponent
}

TEST_CASE("a nested InitGuard leaves LVGL to whoever initialized it") {
    LvglFixture lv;                                          // LVGL already initialized
    { lv::InitGuard inner; }
    CHECK(lv::is_initialized());
}

TEST_CASE("the loop helpers sleep no longer than one refresh period, also when no timer is ready") {
    static_assert(lv::detail::idle_wait_ms(LV_NO_TIMER_READY) == lv::detail::max_idle_wait_ms);
    static_assert(lv::detail::idle_wait_ms(0) == 0);
    static_assert(lv::detail::idle_wait_ms(5) == (5 < LV_DEF_REFR_PERIOD ? 5 : LV_DEF_REFR_PERIOD));
    CHECK(lv::detail::max_idle_wait_ms == LV_DEF_REFR_PERIOD);
}

template<typename L> concept takes_int_points = requires(L l, const lv_point_t* p) { l.points(p, 1u); };
static_assert(!takes_int_points<lv::Line>, "lv_point_t is not lv_point_precise_t, whatever their sizes");

TEST_CASE("Line keeps the precise points it is given") {
    LvglFixture lv;
    static const lv_point_precise_t pts[] = {{10, 20}, {30, 40}};
    auto line = lv::Line::create(lv.screen()).points(pts, 2);
    REQUIRE(line.get_point_count() == 2);
    CHECK(line.get_points()[0].x == 10);
    CHECK(line.get_points()[1].y == 40);
    line.del();
}

TEST_CASE("Object::reset with its own object keeps it, and deletes it once at the end") {
    LvglFixture lv;
    const uint32_t before = lv::ref(lv.screen()).child_count();
    {
        lv::Object obj(lv.screen());
        obj.reset(obj.get());
        CHECK(lv::ref(lv.screen()).child_count() == before + 1); // still there
        CHECK(obj.get() != nullptr);
    }
    CHECK(lv::ref(lv.screen()).child_count() == before);         // deleted once
}

// ============================================================
// Draw buffers from images, label text lifetime, grid cells
// ============================================================

#include <lv/core/lvgl_private.hpp> // a queued draw task's descriptor, for the label test
#include <cstring>

namespace {
template<typename B> concept has_from_image = requires(B b, const lv_image_dsc_t* i) { b.from_image(i); };
}
static_assert(!has_from_image<lv::DrawBuf>, "an owning DrawBuf must not be re-pointed at an image's pixels");
static_assert(has_from_image<lv::DrawBufView>);

TEST_CASE("DrawBuf::copy_of_image owns a copy of the pixels; DrawBufView::from_image views them") {
    LvglFixture lv;
    static uint32_t pixels[4 * 4];
    for (uint32_t i = 0; i < 16; ++i) pixels[i] = 0xFF000000u | i;
    lv_image_dsc_t img{};
    img.header.magic  = LV_IMAGE_HEADER_MAGIC;
    img.header.cf     = LV_COLOR_FORMAT_ARGB8888;
    img.header.w      = 4;
    img.header.h      = 4;
    img.header.stride = 16;
    img.data          = reinterpret_cast<const uint8_t*>(pixels);
    img.data_size     = sizeof(pixels);

    lv::DrawBufView view;
    REQUIRE(view.from_image(&img) == LV_RESULT_OK);
    CHECK(view.get()->data == img.data); // the image's own pixels

    {
        lv::DrawBuf copy = lv::DrawBuf::copy_of_image(&img);
        REQUIRE(copy.get() != nullptr);
        CHECK(copy.get()->data != img.data); // its own allocation
        CHECK(static_cast<uint32_t>(copy.get()->header.w) == 4u);
        CHECK(std::memcmp(copy.get()->data, pixels, sizeof(pixels)) == 0);
    } // destroyed: frees what it allocated
    CHECK(lv::DrawBuf::copy_of_image(nullptr).get() == nullptr);
}

TEST_CASE("draw::label with plain text copies it into the queued draw task") {
    LvglFixture lv;
    static bool copied = false, same_text = false;
    copied = same_text = false;
    auto obj = lv::obj_create(lv.screen()).size(100, 30);
    obj.on(LV_EVENT_DRAW_MAIN, [](lv::Event e) {
        lv_layer_t* layer = e.layer();
        std::string text = "status: a text long enough to live on the heap";
        lv_area_t   area{0, 0, 99, 29};
        lv::draw::label(layer, text.c_str(), area);
        lv_draw_task_t* t = layer->draw_task_head;
        while (t && t->next) t = t->next;
        const auto* dsc = t ? static_cast<const lv_draw_label_dsc_t*>(t->draw_dsc) : nullptr;
        copied    = dsc && dsc->text != text.c_str();
        text.assign(text.size(), 'x'); // changed before the task renders
        same_text = dsc && std::strncmp(dsc->text, "status:", 7) == 0;
    });
    lv::Display(s_disp).refresh_now();
    CHECK(copied);
    CHECK(same_text);
    obj.del();
}

TEST_CASE("grid_cell setters on one child add up across separate calls") {
    LvglFixture lv;
    static const int32_t cols[] = {40, 40, 40, 40, LV_GRID_TEMPLATE_LAST};
    static const int32_t rows[] = {20, 20, 20, 20, LV_GRID_TEMPLATE_LAST};
    auto grid  = lv::obj_create(lv.screen()).size(200, 120);
    lv_obj_set_grid_dsc_array(grid.get(), cols, rows);
    auto child = lv::obj_create(grid);
    lv::grid_cell(child).pos(2, 3);
    lv::grid_cell(child).col_span(2);
    CHECK(lv_obj_get_style_grid_cell_column_pos(child.get(), LV_PART_MAIN) == 2);
    CHECK(lv_obj_get_style_grid_cell_row_pos(child.get(), LV_PART_MAIN) == 3);
    CHECK(lv_obj_get_style_grid_cell_column_span(child.get(), LV_PART_MAIN) == 2);
    CHECK(lv_obj_get_style_grid_cell_x_align(child.get(), LV_PART_MAIN) == LV_GRID_ALIGN_START); // not set: LVGL's default
    lv::grid_cell(child).center();
    CHECK(lv_obj_get_style_grid_cell_column_pos(child.get(), LV_PART_MAIN) == 2);  // untouched
    CHECK(lv_obj_get_style_grid_cell_y_align(child.get(), LV_PART_MAIN) == LV_GRID_ALIGN_CENTER);
    grid.del();
}

TEST_CASE("grid_cell setters keep a position that comes from an attached style") {
    LvglFixture lv;
    static const int32_t cols[] = {40, 40, 40, 40, LV_GRID_TEMPLATE_LAST};
    static const int32_t rows[] = {20, 20, LV_GRID_TEMPLATE_LAST};
    auto grid  = lv::obj_create(lv.screen()).size(200, 80);
    lv_obj_set_grid_dsc_array(grid.get(), cols, rows);
    auto child = lv::obj_create(grid);
    static lv::Style placed;
    placed.reset();
    lv::StyleRef(placed).grid_cell_column_pos(2);
    child.add_style(placed.get());
    lv::grid_cell(child).col_span(2);
    CHECK(lv_obj_get_style_grid_cell_column_pos(child.get(), LV_PART_MAIN) == 2); // still the style's
    CHECK(lv_obj_get_style_grid_cell_column_span(child.get(), LV_PART_MAIN) == 2);
    child.remove_style(placed.get());
    grid.del();
}

// ============================================================
// State<T>: one value, in the subject for the types it holds
// ============================================================

namespace {
template<typename S> concept state_has_set_string = requires(S s) { s.set_string(""); };
template<typename S> concept state_has_get_float  = requires(S s) { s.get_float(); };
template<typename S> concept state_has_bounds     = requires(S s) { s.set_max_value(1); };
template<typename S> concept state_has_previous   = requires(S s) { s.previous(); };
}
static_assert(!state_has_set_string<lv::State<float>>, "a float state has no string subject");
static_assert(!state_has_get_float<lv::State<int>>, "an integer state has no float subject");
static_assert(state_has_bounds<lv::State<int>>);
static_assert(!state_has_bounds<lv::State<lv_color_t>>, "LVGL bounds only integer and float subjects");
static_assert(std::is_same_v<decltype(std::declval<lv::State<int>&>().get()), int>, "read from the subject, by value");

TEST_CASE("State<int>: a clamped write gives the caller and the observers the same value") {
    LvglFixture lv;
    lv::State<int> s(0);
    s.set_max_value(10);
    static int seen_by_observer = -1, seen_through_get = -1;
    seen_by_observer = seen_through_get = -1;
    s.observe_raw([](lv_observer_t* o, lv_subject_t* subject) {
        seen_by_observer = lv_subject_get_int(subject);
        seen_through_get = static_cast<lv::State<int>*>(lv_observer_get_user_data(o))->get();
    }, &s);
    s.set(20);
    CHECK(s.get() == 10);
    CHECK(lv_subject_get_int(s.subject()) == 10);
    CHECK(seen_by_observer == 10);
    CHECK(seen_through_get == 10); // also during the notification
    CHECK(s.previous() == 0);
}

TEST_CASE("State<int>: a write through subject() is what get() returns") {
    LvglFixture lv;
    lv::State<int> s(3);
    lv_subject_set_int(s.subject(), 7);
    CHECK(s.get() == 7);
    int n = s; // conversion, by value
    CHECK(n == 7);
    s += 2;
    CHECK(s.get() == 9);
}

#if LV_USE_FLOAT
TEST_CASE("State<float> holds a float subject, with float bounds") {
    LvglFixture lv;
    lv::State<float> f(1.5f);
    f.set(2.5f);
    CHECK(lv_subject_get_float(f.subject()) == doctest::Approx(2.5f));
    f.set_max_value(2.0f);
    f.set(3.0f);
    CHECK(f.get() == doctest::Approx(2.0f));
}
#endif

TEST_CASE("State of another trivially copyable type stores it, the subject pointing at it") {
    LvglFixture lv;
    struct Pair { int a, b; };
    lv::State<Pair> p(Pair{1, 2});
    static_assert(std::is_same_v<decltype(p.get()), const Pair&>);
    p.set(Pair{3, 4});
    CHECK(p.get().a == 3);
    CHECK(static_cast<const Pair*>(lv_subject_get_pointer(p.subject()))->b == 4);
}

TEST_CASE("State::set() lets LVGL apply a bound set after the value") {
    LvglFixture lv;
    lv::State<int> s(20);
    s.set_max_value(10);
    s.set(20); // the same value as held: LVGL must still clamp it
    CHECK(s.get() == 10);
    static int notified = 0;
    notified = 0;
    s.observe_raw([](lv_observer_t*, lv_subject_t*) { ++notified; });
    notified = 0; // adding an observer notifies it once
    s.set(10);    // unchanged: LVGL notifies nobody
    CHECK(notified == 0);
    s.set(5);
    CHECK(notified == 1);
}

namespace {
struct NoDefault {
    int v;
    explicit NoDefault(int x) : v(x) {}
    NoDefault() = delete;
};
static_assert(std::is_trivially_copyable_v<NoDefault>);
} // namespace

TEST_CASE("State of a stored type without a default constructor") {
    LvglFixture lv;
    lv::State<NoDefault> s(NoDefault{4});
    CHECK(s.get().v == 4);
    s.set(NoDefault{6});
    CHECK(s.get().v == 6);
}
