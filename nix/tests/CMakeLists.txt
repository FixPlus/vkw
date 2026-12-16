cmake_minimum_required(VERSION 3.25)
project(vkw_installed_consumer LANGUAGES CXX)

find_package(vkw 0.0.5 CONFIG REQUIRED)
option(VKW_EXPECT_EXCEPTIONS "Expected public exception setting" ON)
option(VKW_EXPECT_REFERENCE_GUARD "Expected public reference guard setting" OFF)

add_executable(consumer main.cpp validation_a.cpp validation_b.cpp)
target_link_libraries(consumer PRIVATE vkw::vkwrt)
target_compile_definitions(consumer PRIVATE
        VKW_EXPECT_EXCEPTIONS=$<BOOL:${VKW_EXPECT_EXCEPTIONS}>
        VKW_EXPECT_REFERENCE_GUARD=$<BOOL:${VKW_EXPECT_REFERENCE_GUARD}>)

# Windows locates the installed DLL beside the consumer executable.
if(WIN32)
    add_custom_command(TARGET consumer POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:vkw::vkwrt> $<TARGET_FILE_DIR:consumer>
            VERBATIM)
endif()

include(api/Checks.cmake)
vkw_project_warnings(consumer)
vkw_project_sanitizers(consumer)
if(vkw_SANITIZERS_ENABLED AND NOT VKW_ENABLE_SANITIZERS)
    message(FATAL_ERROR "This instrumented-package test consumer requires VKW_ENABLE_SANITIZERS=ON")
endif()
get_target_property(vkw_public_roots vkw::vkwrt INTERFACE_INCLUDE_DIRECTORIES)
vkw_add_api_checks(installed_api_checks vkw::vkwrt ${vkw_public_roots})

enable_testing()
add_test(NAME installed-consumer COMMAND consumer)
