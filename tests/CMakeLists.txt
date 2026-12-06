# lv uses LVGL's current names only: its tests build without LVGL's API maps,
# which keep older names working.
set(LV_TEST_NO_API_MAPS LV_DISABLE_API_MAPPING)

# Zero-cost assembly comparison test
add_executable(zero_cost_test zero_cost_test.cpp)
target_link_libraries(zero_cost_test PRIVATE lv::lv)
target_compile_definitions(zero_cost_test PRIVATE ${LV_TEST_NO_API_MAPS})

# Compile-only API smoke test (catches overload ambiguities, missing methods)
add_executable(api_smoke_test api_smoke_test.cpp)
target_link_libraries(api_smoke_test PRIVATE lv::lv)
target_compile_definitions(api_smoke_test PRIVATE ${LV_TEST_NO_API_MAPS})

# Runtime tests with doctest
add_executable(lv_test lv_test.cpp)
target_link_libraries(lv_test PRIVATE lv::lv)
target_compile_definitions(lv_test PRIVATE ${LV_TEST_NO_API_MAPS})
add_test(NAME lv_test COMMAND lv_test)



# The committed generated headers are what gen_wrappers.py makes from the LVGL
# this build uses, when it is the version they come from (scripts/check_generated.py).
find_package(Python3 COMPONENTS Interpreter)
get_target_property(_lv_lvgl_dir lvgl SOURCE_DIR)
if(Python3_Interpreter_FOUND AND _lv_lvgl_dir)
    add_test(NAME lv_generated_up_to_date
             COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/../scripts/check_generated.py" "${_lv_lvgl_dir}")
    # Skipped on an LVGL other than the one the headers come from.
    set_tests_properties(lv_generated_up_to_date PROPERTIES SKIP_RETURN_CODE 77)
endif()

# lv's wrappers of LVGL functions whose headers lack extern "C" link even when
# LVGL is included first (it only has to link: nothing runs).
add_executable(include_order_test include_order_test.cpp)
target_link_libraries(include_order_test PRIVATE lv::lv)
add_test(NAME include_order_test COMMAND include_order_test)
