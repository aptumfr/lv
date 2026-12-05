# API Gap: No fluent factory for plain `lv_obj_create`

**Resolved:** `lv::obj_create(parent)` was added as suggested below (commit
8e619b4); see "Picking the right type" in CPP_API_GUIDE.md.

## Problem

Every typed widget has a `::create(parent)` factory that returns a wrapper
with the full fluent API (`ObjectMixin` + `StyleMixin` + `EventMixin`):

```cpp
auto btn = lv::Button::create(parent).size(100, 50);
auto lbl = lv::Label::create(parent).text("Hello");
```

But there is no equivalent for creating a **plain `lv_obj`** (the generic
LVGL base object) with fluent setters. The three existing options each have
a drawback:

| Approach | Issue |
|----------|-------|
| `lv::Object(parent)` | RAII owner, but inherits only `ObjectView` — **no fluent setters** |
| `lv::Box::create(parent)` | Has fluent API, but applies `Box` defaults (clears `LV_OBJ_FLAG_SCROLLABLE`) — not a bare `lv_obj` |
| `lv::ref(lv_obj_create(parent))` | Works, but mixes a raw C call into otherwise pure C++ code |

## Where this hurts

Any code that needs an unstyled scaffolding object — overlay backdrops,
transparent layout containers, intermediate layers — is forced to fall back
to the C/C++ hybrid:

```cpp
// Current workaround: raw C call wrapped for fluent API
auto root = lv::ref(lv_obj_create(lv::layer_top().get()));
root.remove_all_styles();
root.size(LV_PCT(100), LV_PCT(100));
```

This pattern appears in `popup_registry.cpp` (overlay root + content layer)
and will recur in any code that builds transparent scaffolding on
`lv_layer_top()`, `lv_layer_sys()`, or as intermediate containers.

## Suggested fix

Add a free function that creates a bare `lv_obj` and returns an `ObjectRef`:

```cpp
// in lv/lv.hpp or lv/core/objectref.hpp
namespace lv {

/// Create a plain lv_obj (no widget defaults) with the fluent API.
inline ObjectRef obj_create(lv_obj_t* parent) noexcept {
    return ObjectRef(lv_obj_create(parent));
}

inline ObjectRef obj_create(ObjectView parent) noexcept {
    return obj_create(parent.get());
}

} // namespace lv
```

This allows:

```cpp
auto root = lv::obj_create(lv::layer_top())
    .remove_all_styles()
    .size(LV_PCT(100), LV_PCT(100))
    .bg_color(lv::rgb(0x000000))
    .bg_opa(128)
    .clickable();
```

No raw C calls, full fluent chaining, no `Box` side-effects.

## Why not extend `Box::create`?

`Box::create` intentionally clears `LV_OBJ_FLAG_SCROLLABLE` as a UX
default for styled containers. A plain `lv_obj` should preserve LVGL's
default flags exactly. These are different intents — `Box` is a styled
container widget, `obj_create` is a raw building block.
