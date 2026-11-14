# LVGL wrapper generation

`gen_wrappers.py` reads LVGL's public headers and supplements the handwritten
C++ wrappers. It finds LVGL beside `lv`, in the enclosing project's
`third_party/lvgl`, or through `LVGL_DIR`. An explicit `--lvgl-src` names the
public header directory directly.

```sh
python3 -B scripts/gen_wrappers.py --report
python3 -B scripts/gen_wrappers.py --list-skipped
python3 -B scripts/gen_wrappers.py --dry-run
python3 -B scripts/gen_wrappers.py --output-dir /tmp/lv-generated
python3 -B -m unittest discover -s scripts -p test_gen_wrappers.py
```

The report accounts for every parsed declaration, including families without a
configured wrapper destination. `MANUAL` and `GENERATED` count existing C-call
references in wrapper code; `NEW` counts generation candidates. These counts
are a source inventory, not proof that a wrapper compiles in every LVGL
configuration. `SKIP` includes unconfigured families, deprecated declarations,
variadic functions needing explicit forwarding, and factories needing ownership
handling. `--list-skipped` gives individual reasons. The legacy
`check_api_coverage.sh` command delegates to this same inventory.

Instance operations are generated inside the corresponding class or mixin.
Public drawing functions not covered by handwritten wrappers are emitted in
`lv::draw`, through `draw/api.gen.hpp`, included by `<lv/draw/draw.hpp>`.
Public class-descriptor operations are emitted in `lv::obj_class`, through
`core/obj_class.gen.hpp`, included by `<lv/lv.hpp>`.

These namespace functions forward the C API without taking ownership. In
particular, `lv::obj_class::create_obj()` returns a raw pointer and
`lv::obj_class::init_obj()` retains LVGL's initialization contract. They do not
construct C++ widget owners or add allocation, callback storage or validation.

Callback declarations and array parameters retain their C signatures. Generated
wrappers preserve the public declaration's feature conditions, including
`#elif` and `#else` branches. Public low-level APIs are not excluded merely
because they are low-level. Keep genuinely necessary exceptions in
`gen_overrides.yaml`, with a specific reason.

When updating LVGL, generate into a temporary directory first, inspect the
changes, and compile the resulting headers with the supported configurations.
The parser handles C declarations, not arbitrary preprocessor macro expansion;
the report describes the declarations it recognizes.
