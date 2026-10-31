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


if __name__ == "__main__":
    unittest.main()
