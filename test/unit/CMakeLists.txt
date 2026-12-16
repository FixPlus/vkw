find_package(GTest CONFIG REQUIRED)
include(GoogleTest)

# Only the tests select this driver; applications using vkw keep normal discovery.
set(VKW_TEST_SWIFTSHADER_ICD "$ENV{VKW_TEST_SWIFTSHADER_ICD}" CACHE FILEPATH
        "SwiftShader ICD manifest for the target platform (empty: system driver)")

add_executable(vkw_unit_tests LibraryTests.cpp DeviceTests.cpp AllocationTests.cpp HostAllocatorTests.cpp RenderPassTests.cpp BufferTests.cpp PipelineInfoTests.cpp CommandTests.cpp ReferenceGuardTests.cpp)
target_sources(vkw_unit_tests PRIVATE BufferTransferTests.cpp ComputeTests.cpp RenderTests.cpp FailureTests.cpp ConfigInfoTests.cpp ImageTests.cpp MemoryStatisticsTests.cpp StagingImageTests.cpp)
if(VKW_TEST_SWIFTSHADER_ICD)
    target_compile_definitions(vkw_unit_tests PRIVATE VKW_TEST_EXPECT_SWIFTSHADER)
    set(vkw_test_properties ENVIRONMENT "VK_DRIVER_FILES=${VKW_TEST_SWIFTSHADER_ICD}")
endif()
target_link_libraries(vkw_unit_tests PRIVATE ${VKW_RUNTIME_LIB} GTest::gtest_main)
vkw_project_warnings(vkw_unit_tests)
vkw_project_sanitizers(vkw_unit_tests)
# Keep Windows test executables beside vkwrt.dll, including multi-config builds.
set_target_properties(vkw_unit_tests PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${VKW_PROJECT_BIN}")

# Cross builds must not execute target binaries during compilation. Discovery
# happens when CTest is invoked on a host capable of running the executable.
gtest_discover_tests(vkw_unit_tests
        DISCOVERY_MODE PRE_TEST
        TEST_FILTER "FakeLoader*"
        TEST_PREFIX "vkw."
        PROPERTIES LABELS "unit;fake" TIMEOUT 60)
gtest_discover_tests(vkw_unit_tests
        DISCOVERY_MODE PRE_TEST
        TEST_FILTER "-FakeLoader*"
        TEST_PREFIX "vkw."
        PROPERTIES LABELS "unit;driver" TIMEOUT 60 ${vkw_test_properties})

add_test(NAME vkw.generator.feature-map
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/scripts/tests/test_device_feature_map.py")
set_tests_properties(vkw.generator.feature-map PROPERTIES LABELS "unit;generator")
