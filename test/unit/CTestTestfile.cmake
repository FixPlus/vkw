# Relocatable entry point for the packaged Windows unit-test executable.
# The source build discovers individual cases; this bundle runs the whole suite.
add_test(vkw.unit "${CMAKE_CURRENT_LIST_DIR}/bin/vkw_unit_tests.exe")
set_tests_properties(vkw.unit PROPERTIES LABELS "unit" TIMEOUT 30)
