cmake_minimum_required(VERSION 3.25)
# Also support an installed-package build of just these examples, without GTest.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(vkw_examples LANGUAGES CXX)
    find_package(vkw CONFIG REQUIRED)
    set(VKW_RUNTIME_LIB vkw::vkwrt)
endif()

include("${CMAKE_CURRENT_LIST_DIR}/../../nix/tests/api/Warnings.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/../../nix/tests/api/Sanitizers.cmake")

function(add_example example_name)
    add_executable(${example_name} ${example_name}/main.cpp)
    target_compile_features(${example_name} PRIVATE cxx_std_20)
    target_link_libraries(${example_name} PRIVATE ${VKW_RUNTIME_LIB})
    vkw_project_warnings(${example_name})
    vkw_project_sanitizers(${example_name})
    if(WIN32)
        add_custom_command(TARGET ${example_name} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    $<TARGET_FILE:${VKW_RUNTIME_LIB}> $<TARGET_FILE_DIR:${example_name}>
                VERBATIM)
    endif()
endfunction()

add_example(hello_world)
add_example(compute)
add_example(offscreen_render)
