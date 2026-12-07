# lv:: Modern C++20 Bindings for LVGL

Zero-cost, type-safe C++20 wrapper for the [LVGL](https://lvgl.io) embedded graphics library.

## Quick Start

```cpp
#include <lv/lv.hpp>

int main() {
    lv::init();
    lv::X11Display display("Hello", 480, 320);

    lv::Label::create(lv::screen_active())
        .text("Hello, LVGL!")
        .center();

    lv::run();
}
```

## Features

- **Zero-cost abstractions** - Every wrapper is `sizeof(void*)`, producing identical assembly to C
- **Type-safe events** - Compile-time verified callbacks with member function pointers
- **Fluent API** - Method chaining for declarative, readable UI code
- **Reactive state** - `State<T>` with automatic UI updates via LVGL's observer system
- **Modern C++20** - Concepts, `[[nodiscard]]`, `noexcept`, no exceptions
- **Header-only** - Easy integration, just add to include path
- **35 widgets wrapped** - Full coverage of LVGL widget set
- **UI automation ready** - Built-in `name()` for widget identification in testing and debugging
- **Generated from LVGL** - Wrappers for LVGL's public functions are generated from its headers and committed (`scripts/gen_wrappers.py`), on objects, widgets, events, fonts, and on owning classes and non-owning handles (`TimerRef`, `GroupRef`, `StyleRef`)

## Example: Counter App

```cpp
class CounterApp : public lv::Component<CounterApp> {
    lv::State<int> m_count{0};

public:
    lv::ObjectView build(lv::ObjectView parent) {
        auto root = lv::vbox(parent).fill().center_content();

        lv::Label::create(root)
            .bind_text(m_count, "Count: %d");

        auto buttons = lv::hbox(root).gap(10);

        lv::Button::create(buttons)
            .text("-")
            .on_click<&CounterApp::decrement>(this);

        lv::Button::create(buttons)
            .text("+")
            .on_click<&CounterApp::increment>(this);

        return root;
    }

private:
    void increment(lv::Event) { ++m_count; }
    void decrement(lv::Event) { --m_count; }
};
```

## Building

### Directory Structure

Place LVGL as a sibling directory:
```
parent/
├── lvgl/          # LVGL 9.6 source
└── lv/            # This project
```

Or specify a custom path with `-DLVGL_DIR`.

### Build Commands

```bash
cd lv
cmake -B build
cmake --build build
./build/examples/hello
```

With custom LVGL path:
```bash
cmake -B build -DLVGL_DIR=/path/to/lvgl
```

With the stock LVGL 9.6.0 release, whose `lv_arc.c` does not compile with
argument checks on (fixed in LVGL after the release), turn them off for both C
and C++ (a plain `-DLV_USE_CHECK_ARG=0` would only set a CMake variable):
```bash
cmake -B build -DLVGL_DIR=/path/to/lvgl \
      -DCMAKE_C_FLAGS=-DLV_USE_CHECK_ARG=0 -DCMAKE_CXX_FLAGS=-DLV_USE_CHECK_ARG=0
cmake --build build
```

### Exceptions, RTTI and the C++ standard library

lv's headers build with and without exceptions and RTTI. By default the
`lv::lv` CMake target leaves both as each consumer has them: lv is
header-only, so a flag it gave would reach every C++ source of a target that
links it, not lv alone. To set them for every consumer with GCC and Clang:

```bash
cmake -B build -DLVGL_DIR=/path/to/lvgl \
  -DLV_CPP_ENABLE_EXCEPTIONS=OFF -DLV_CPP_ENABLE_RTTI=OFF
```

Each option is `ON`, `OFF` or empty (the default, the consumer's own). They
do not affect LVGL's C sources and do not remove the C++ standard library:
normal `g++` builds still link `libstdc++` when needed, and Clang uses its
selected C++ standard library. To set them for one target only, give that
target the flags itself (`target_compile_options(my_app PRIVATE
-fno-exceptions -fno-rtti)`). They are independent of
`LV_CPP_USE_STD_FUNCTION`, which defaults to `OFF`. On other compilers,
configure the equivalent language options through your toolchain.

A regular application can use `std::string`, containers and other standard
library facilities while exceptions and RTTI remain disabled. Those flags do
not make all library failure paths recoverable without exceptions.

For a minimal consumer that needs no C++ standard-library linkage, apply the
additional flags to the application target, not globally:

```cmake
target_link_libraries(my_app PRIVATE lv::lv)
target_compile_options(my_app PRIVATE -ffreestanding -fno-exceptions -fno-rtti)
target_link_options(my_app PRIVATE -nostdlib++)
```

This recipe requires a compiler supporting `-nostdlib++` (verified with GCC
15.2 and Clang 18). The extra flags are opt-in: `-ffreestanding` changes compiler
assumptions; `-nostdlib++` stops automatic C++ standard-library linking. The
application and its dependencies must not require unsupplied C++ runtime
symbols. C libraries and compiler support libraries may still be needed.
Freestanding compilation alone does not provide bare-metal startup code.

For static C++ standard-library linkage instead of omission, GCC's
`-static-libstdc++` embeds the required library code; it does not remove it.

### Requirements

- C++20 compiler (GCC 11+, Clang 14+, MSVC 2022+)
- CMake 3.20+
- LVGL 9.6 or later (stock 9.6.0 needs argument checks off: see the command
  under Build Commands)

The generated wrappers come from LVGL 9.6.0 (`scripts/generated_from.txt`). On
a later LVGL, lv builds; functions that LVGL adds there have no wrapper until
the headers are regenerated (`scripts/gen_wrappers.py`), and the test that
compares them with the generator is skipped.

For an older LVGL, use the last lv commit that targets it, tagged
`lvgl-<version>`: `git checkout lvgl-9.5` for LVGL 9.5.
- X11 or SDL2 (for display backend in examples/demos)

## Documentation

- [Changelog](CHANGELOG.md) - What changed, and what to change in your code
- [Architecture](docs/ARCHITECTURE.md) - Design principles and patterns
- [API Guide](docs/CPP_API_GUIDE.md) - Complete API reference with C comparison
- [Naming Conventions](docs/NAMING_CONVENTIONS.md) - Consistent naming rules

## Design Philosophy

**C++ is the only UI language** - no DSL, no XML, no moc, and no code generation in your build. Just pure C++20.

```cpp
// Type-safe: compiler verifies method exists and signature matches
button.on_click<&MyApp::handle_click>(this);

// Zero allocation: stateless lambdas decay to function pointers
button.on_click([](lv::Event e) { /* ... */ });

// Reactive: UI auto-updates when state changes
lv::State<int> value{0};
label.bind_text(value, "Value: %d");
value.set(42);  // Label updates automatically
```

## License

AGPL-3.0-only
