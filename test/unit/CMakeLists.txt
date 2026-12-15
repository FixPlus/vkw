find_package(GTest CONFIG REQUIRED)
include(GoogleTest)

add_executable(vkw_unit_tests LibraryTests.cpp)
target_link_libraries(vkw_unit_tests PRIVATE ${VKW_RUNTIME_LIB} GTest::gtest_main)
# Keep Windows test executables beside vkwrt.dll, including multi-config builds.
set_target_properties(vkw_unit_tests PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${VKW_PROJECT_BIN}")

# Cross builds must not execute target binaries during compilation. Discovery
# happens when CTest is invoked on a host capable of running the executable.
gtest_discover_tests(vkw_unit_tests
        DISCOVERY_MODE PRE_TEST
        TEST_PREFIX "vkw."
        PROPERTIES LABELS "unit" TIMEOUT 30)
