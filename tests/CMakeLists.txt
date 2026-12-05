# Zero-cost assembly comparison test
add_executable(zero_cost_test zero_cost_test.cpp)
target_link_libraries(zero_cost_test PRIVATE lv::lv)

# Compile-only API smoke test (catches overload ambiguities, missing methods)
add_executable(api_smoke_test api_smoke_test.cpp)
target_link_libraries(api_smoke_test PRIVATE lv::lv)

# Runtime tests with doctest
add_executable(lv_test lv_test.cpp)
target_link_libraries(lv_test PRIVATE lv::lv)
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
