"""Regression checks for constness of generated C API wrappers."""
import unittest

from gen_wrappers import CFunction, Param, classify_method, gen_method_code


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


if __name__ == "__main__":
    unittest.main()
