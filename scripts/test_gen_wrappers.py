"""Regression checks for generated C API wrappers."""
import tempfile
import unittest
from pathlib import Path

from gen_wrappers import (CFunction, Param, classify_method, dedupe_methods, gen_method_code, parse_headers,
                          should_skip_func)


class ConstnessTests(unittest.TestCase):
    def test_embedded_storage_requires_const_c_parameter(self):
        for class_name, prefix, c_type in [
            ("State", "lv_subject", "lv_subject_t"),
            ("Style", "lv_style", "lv_style_t"),
            ("Anim", "lv_anim", "lv_anim_t"),
        ]:
            for is_const in (False, True):
                with self.subTest(class_name=class_name, is_const=is_const):
                    parameter = ("const " if is_const else "") + c_type + "*"
                    function = CFunction("int", prefix + "_get_value",
                                         [Param(parameter, "self")], is_const=is_const)
                    method = classify_method(function, prefix, class_name, False, "get_value")
                    self.assertEqual(method.is_const, is_const)
                    self.assertEqual(" const noexcept" in gen_method_code(method), is_const)
                    self.assertIn("return " + function.name, gen_method_code(method))

    def test_pointer_backed_getter_remains_const(self):
        function = CFunction("int", "lv_display_get_value", [Param("lv_display_t*", "self")])
        method = classify_method(function, "lv_display", "Display", False, "get_value")
        self.assertTrue(method.is_const)


class DeprecationTests(unittest.TestCase):
    # LVGL 9.6 marks what v10 removes LV_DEPRECATED, with a string, or a macro
    # naming one: neither is wrapped.
    def test_deprecated_functions_are_not_wrapped(self):
        header = """
LV_DEPRECATED("Use lv_obj_set_hidden(obj, en), not this (it logs).")
void lv_obj_old(lv_obj_t * obj, int32_t v);
#define OLD2_MSG "use something else"
LV_DEPRECATED(OLD2_MSG)
void lv_obj_old2(lv_obj_t * obj);
void lv_obj_new(lv_obj_t * obj, int32_t v);
"""
        with tempfile.TemporaryDirectory() as tmp:
            Path(tmp, "lv_test.h").write_text(header)
            functions = {f.name: f for f in parse_headers(Path(tmp))}
        self.assertTrue(functions["lv_obj_old"].deprecated)
        self.assertTrue(functions["lv_obj_old2"].deprecated)
        self.assertFalse(functions["lv_obj_new"].deprecated)
        self.assertEqual(should_skip_func(functions["lv_obj_old"], set(), set()), "deprecated")
        self.assertIsNone(should_skip_func(functions["lv_obj_new"], set(), set()))


class ReceiverTests(unittest.TestCase):
    # lv_obj_null_on_delete(lv_obj_t ** obj_ptr) takes a pointer the caller
    # keeps: made a method, it passed the object, and failed once called.
    def test_only_one_pointer_to_the_object_makes_a_method(self):
        header = """
void lv_obj_null_on_delete(lv_obj_t ** obj_ptr);
void lv_obj_set_x(lv_obj_t * obj, int32_t x);
int32_t lv_obj_get_x(const lv_obj_t * obj);
"""
        with tempfile.TemporaryDirectory() as tmp:
            Path(tmp, "lv_test.h").write_text(header)
            functions = {f.name: f for f in parse_headers(Path(tmp))}
        reason = should_skip_func(functions["lv_obj_null_on_delete"], set(), set())
        self.assertIsNotNone(reason)
        self.assertIn("not expected self type", reason)
        self.assertIsNone(should_skip_func(functions["lv_obj_set_x"], set(), set()))
        self.assertIsNone(should_skip_func(functions["lv_obj_get_x"], set(), set()))


class SkipListTests(unittest.TestCase):
    # These move coordinates behind LVGL's back, or redo what LVGL does itself:
    # as methods of every object, they read like ways to place or size one.
    def test_functions_lvgl_undoes_or_does_itself_are_not_methods(self):
        from gen_wrappers import load_overrides
        skip, _ = load_overrides()
        for name in ("lv_obj_move_children_by", "lv_obj_move_to", "lv_obj_refr_pos",
                     "lv_obj_refr_size", "lv_obj_refresh_self_size"):
            with self.subTest(name=name):
                function = CFunction("void", name, [Param("lv_obj_t*", "obj")])
                self.assertEqual(should_skip_func(function, skip, set()), "in skip list")


class OverloadTests(unittest.TestCase):
    # A style property's getter and setter share a name: both are generated.
    def test_a_getter_and_a_setter_of_one_name_are_both_kept(self):
        getter = CFunction("int32_t", "lv_obj_get_style_width",
                           [Param("const lv_obj_t*", "obj"), Param("lv_part_t", "part")], is_const=True)
        setter = CFunction("void", "lv_obj_set_style_width",
                           [Param("lv_obj_t*", "obj"), Param("int32_t", "value"), Param("lv_style_selector_t", "selector")])
        methods = [classify_method(f, "lv_obj_set_style", "StyleMixin", True, "width") for f in (getter, setter)]
        kept = dedupe_methods(methods + [methods[1]])
        self.assertEqual(len(kept), 2)


class PublicApiGenerationTests(unittest.TestCase):
    def test_public_includes_compile_with_installed_and_esp_idf_layouts(self):
        import shutil
        import subprocess
        from gen_wrappers import ModuleInfo, gen_namespace_content
        compiler = shutil.which('c++')
        if not compiler:
            self.skipTest('A C++ compiler is needed for the include-layout regression')
        function = CFunction('void', 'lv_draw_probe', [], source_file='draw/lv_draw_probe.h')
        module = ModuleInfo('lv::draw', 'draw/api.gen.hpp', False,
                            namespace='lv::draw', functions=[function])
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            public = root / 'include' / 'lvgl'
            (public / 'draw').mkdir(parents=True)
            (root / 'lvgl.h').write_text('#pragma once\n')
            (root / 'lv' / 'core').mkdir(parents=True)  # what generated headers include LVGL through
            (root / 'lv' / 'core' / 'lvgl.hpp').write_text('#pragma once\nextern "C" {\n#include <lvgl.h>\n}\n')
            (public / 'draw' / 'lv_draw_probe.h').write_text('void lv_draw_probe();\n')
            (root / 'generated.hpp').write_text(gen_namespace_content(module))
            source = root / 'probe.cpp'
            source.write_text('#include "generated.hpp"\nvoid probe() { lv::draw::probe(); }\n')
            for installed in (False, True):
                with self.subTest(installed=installed):
                    args = [compiler, '-std=c++20', '-fsyntax-only', '-I' + str(root)]
                    if installed:
                        args += ['-I' + str(root / 'include')]
                    subprocess.run(args + [str(source)], check=True, capture_output=True)

    def parse(self, text):
        with tempfile.TemporaryDirectory() as tmp:
            Path(tmp, "lv_test.h").write_text(text)
            return {f.name: f for f in parse_headers(Path(tmp))}

    def test_callback_parameters_keep_their_names_and_nested_commas(self):
        from gen_wrappers import ModuleInfo, gen_namespace_content
        funcs = self.parse('''
void lv_draw_line_iterate(lv_draw_task_t * t, lv_draw_line_dsc_t * dsc,
    void (*draw_line_cb)(lv_draw_task_t * t, const lv_draw_line_dsc_t * dsc));
''')
        f = funcs['lv_draw_line_iterate']
        self.assertEqual(len(f.params), 3)
        self.assertEqual(f.params[2].name, 'draw_line_cb')
        module = ModuleInfo('lv::draw', 'draw/api.gen.hpp', False, namespace='lv::draw', functions=[f])
        code = gen_namespace_content(module)
        self.assertIn('void (*draw_line_cb)(lv_draw_task_t * t, const lv_draw_line_dsc_t * dsc)', code)
        self.assertIn('::lv_draw_line_iterate(t, dsc, draw_line_cb);', code)

    def test_feature_conditions_survive_elif_and_else(self):
        from gen_wrappers import gen_file_content, ModuleInfo
        funcs = self.parse('''
#ifndef LV_TEST_H
#define LV_TEST_H
#ifdef __cplusplus
extern "C" {
#endif
#if LV_USE_FOO
void lv_obj_foo(lv_obj_t * obj);
#elif LV_USE_BAR
void lv_obj_bar(lv_obj_t * obj);
#else
void lv_obj_plain(lv_obj_t * obj);
#endif
#ifdef __cplusplus
}
#endif
#endif
''')
        self.assertEqual(funcs['lv_obj_foo'].guards, ('LV_USE_FOO',))
        self.assertEqual(funcs['lv_obj_bar'].guards, ('!((LV_USE_FOO)) && (LV_USE_BAR)',))
        self.assertEqual(funcs['lv_obj_plain'].guards, ('!((LV_USE_FOO) || (LV_USE_BAR))',))
        f = funcs['lv_obj_bar']
        method = classify_method(f, 'lv_obj', 'ObjectMixin', True, 'bar')
        code = gen_file_content(ModuleInfo('ObjectMixin', 'core/object.hpp', True, methods=[method]))
        self.assertIn('#if (!((LV_USE_FOO)) && (LV_USE_BAR))', code)
        self.assertNotIn('LV_TEST_H', code)
        self.assertIsNone(should_skip_func(funcs['lv_obj_foo'], set(), set()))

    def test_inline_function_body_is_not_mistaken_for_a_declaration(self):
        funcs = self.parse('''
static inline int lv_obj_answer(lv_obj_t * obj) { return lv_obj_other(obj); }
''')
        self.assertEqual(list(funcs), ['lv_obj_answer'])

    def test_function_attributes_are_retained(self):
        f = self.parse('LV_ATTRIBUTE_FLUSH_READY bool lv_display_flush_is_last(lv_display_t * display);')['lv_display_flush_is_last']
        self.assertEqual(f.return_type, 'bool')
        method = classify_method(f, 'lv_display', 'Display', False, 'flush_is_last')
        self.assertIn('LV_ATTRIBUTE_FLUSH_READY bool flush_is_last', gen_method_code(method))

    def test_array_parameter_name_stays_inside_its_declaration(self):
        from gen_wrappers import parse_params
        p = parse_params('const int32_t columns[], int count')
        self.assertEqual(p[0].decl(), 'const int32_t columns[]')
        self.assertEqual(p[1].name, 'count')

    def test_public_custom_class_apis_are_not_excluded(self):
        from gen_wrappers import load_overrides, DEFAULT_SKIP
        skip, _ = load_overrides()
        self.assertNotIn('lv_obj_class_create_obj', skip)
        self.assertNotIn('lv_obj_class_init_obj', skip)
        self.assertEqual(DEFAULT_SKIP, {'_lv_'})

    def test_unmapped_families_are_accounted_for_in_report(self):
        import argparse
        import contextlib
        import io
        from gen_wrappers import run
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / 'lv_test.h').write_text('int lv_unconfigured_ping(int value);\n')
            args = argparse.Namespace(lvgl_src=root, module='', report=True, list_skipped=False,
                                      dry_run=False, output_dir=root / 'out')
            output = io.StringIO()
            with contextlib.redirect_stdout(output):
                self.assertEqual(run(args), 0)
            self.assertIn('Unmapped families', output.getvalue())
            self.assertRegex(output.getvalue(), r'TOTAL\s+1\s+0\s+0\s+0\s+1')
            self.assertFalse((root / 'out').exists())

    def test_explicit_lvgl_directory_is_not_silently_replaced(self):
        import os
        from unittest.mock import patch
        from gen_wrappers import default_lvgl_headers
        with patch.dict(os.environ, {'LVGL_DIR': '/missing/explicit-lvgl'}):
            self.assertEqual(default_lvgl_headers(), Path('/missing/explicit-lvgl/include/lvgl'))

    def test_auto_detection_finds_the_embedded_lvgl_tree(self):
        import os
        from unittest.mock import patch
        import gen_wrappers
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            lv = root / 'modules' / 'lv'
            headers = root / 'third_party' / 'lvgl' / 'include' / 'lvgl'
            headers.mkdir(parents=True)
            with patch.dict(os.environ, {}, clear=True), patch.object(gen_wrappers, 'ROOT', lv):
                self.assertEqual(gen_wrappers.default_lvgl_headers(), headers)

    def test_documentation_mentions_do_not_count_as_wrappers(self):
        from gen_wrappers import scan_wrapped_functions
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / 'example.hpp').write_text('''
// lv_obj_missing(obj)
/* lv_obj_also_missing(obj); */
void wrapper() { lv_obj_actual(obj); lv_3dtexture_set_src(obj, src); }
''')
            self.assertEqual(scan_wrapped_functions(root), {'lv_obj_actual', 'lv_3dtexture_set_src'})



class HandleTests(unittest.TestCase):
    # A non-owning handle gets the functions its own body does not call, even
    # those the owning class beside it wraps (Timer::del is not TimerRef's).
    def test_a_handle_counts_only_its_own_class_body_as_wrapped(self):
        from gen_wrappers import scan_class_calls
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / 'timer.hpp').write_text('''
class Timer {
    void del() { lv_timer_delete(m_timer); }
    void inner() { if (x) { lv_timer_pause(m_timer); } }
};
class TimerRef {
    void pause() const { lv_timer_pause(m_timer); }
#include "timer_ref.gen.hpp"
};
''')
            self.assertEqual(scan_class_calls(root, 'timer.hpp', 'TimerRef'), {'lv_timer_pause'})
            self.assertEqual(scan_class_calls(root, 'timer.hpp', 'Timer'), {'lv_timer_delete', 'lv_timer_pause'})
            self.assertEqual(scan_class_calls(root, 'timer.hpp', 'Missing'), set())

    def test_a_mixin_counts_only_its_hierarchy_headers_as_wrapped(self):
        from gen_wrappers import scan_files_calls
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / 'core').mkdir()
            (root / 'core/object.hpp').write_text('void a() { lv_obj_get_x(o); }\n')
            (root / 'core/component.hpp').write_text('void b() { lv_obj_get_event_count(o); }\n')
            self.assertEqual(scan_files_calls(root, ['core/object.hpp', 'core/missing.hpp']), {'lv_obj_get_x'})

    def test_handle_methods_return_the_handle(self):
        function = CFunction("void", "lv_timer_set_repeat_count", [Param("lv_timer_t*", "timer"), Param("int32_t", "n")])
        code = gen_method_code(classify_method(function, "lv_timer", "TimerRef", False, "set_repeat_count"))
        self.assertIn("TimerRef& set_repeat_count(int32_t n) noexcept", code)
        self.assertIn("lv_timer_set_repeat_count(m_timer, n);", code)


if __name__ == "__main__":
    unittest.main()
