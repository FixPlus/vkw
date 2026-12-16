cmake_minimum_required(VERSION 3.25)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED TRUE)
set(CMAKE_CXX_EXTENSIONS OFF)

project(vkw VERSION 0.0.5 LANGUAGES CXX C)
include(GNUInstallDirs)
include(CTest)
include(nix/tests/api/Warnings.cmake)
include(nix/tests/api/Sanitizers.cmake)

option(VKW_ENABLE_REFERENCE_GUARD "Toggle ReferenceGuard checker. Defaulted OFF" OFF)
option(VKW_ENABLE_EXCEPTIONS "Toggle exception use. Defaulted ON" ON)
option(VKW_ENABLE_API_CHECKS "Compile public headers and representative APIs" ${BUILD_TESTING})
option(VKW_ENABLE_EXAMPLE_BUILD "Toggle examples build. Defaulted OFF" OFF)

set(vkw_linux_backend_default OFF)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(vkw_linux_backend_default ON)
endif()
option(VKW_ENABLE_XLIB "Expose the Linux Xlib surface backend" ${vkw_linux_backend_default})
option(VKW_ENABLE_XCB "Expose the Linux XCB surface backend" ${vkw_linux_backend_default})
option(VKW_ENABLE_WAYLAND "Reserved; Wayland is not supported" OFF)
if(VKW_ENABLE_WAYLAND)
    message(FATAL_ERROR "The Wayland backend is not supported or verified")
endif()
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" AND (VKW_ENABLE_XLIB OR VKW_ENABLE_XCB))
    message(FATAL_ERROR "Xlib/XCB backends require Linux")
endif()
set(vkw_XLIB_ENABLED ${VKW_ENABLE_XLIB})
set(vkw_XCB_ENABLED ${VKW_ENABLE_XCB})

include(cmake/find_dependencies_private.cmake)

set(VKW_RUNTIME_LIB "vkwrt")
set(VKW_PROJECT_BIN "${CMAKE_CURRENT_BINARY_DIR}/bin")
set(VKW_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/include/vkw")

string(REPLACE "." ";" VERSION_LIST ${PROJECT_VERSION})
list(GET VERSION_LIST 0 VKW_VERSION_MAJOR)
list(GET VERSION_LIST 1 VKW_VERSION_MINOR)
list(GET VERSION_LIST 2 VKW_VERSION_REV)
configure_file(LibraryVersion.inc.in ${CMAKE_CURRENT_BINARY_DIR}/include/vkw/LibraryVersion.inc)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/include/vkw/LibraryVersion.inc DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/vkw)

configure_file(external/SPIRV-Reflect/include/spirv/unified1/spirv.h ${CMAKE_CURRENT_BINARY_DIR}/include/spirv/unified1/spirv.h COPYONLY)
configure_file(external/SPIRV-Reflect/spirv_reflect.h ${CMAKE_CURRENT_BINARY_DIR}/include/spirv_reflect.h COPYONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/include/spirv/unified1/spirv.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/spirv/unified1)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/include/spirv_reflect.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

# Runtime.h exposes VMA's API. Ship the same header used to compile the runtime.
configure_file(${VKW_VMA_INCLUDE_DIR}/vk_mem_alloc.h ${CMAKE_CURRENT_BINARY_DIR}/include/vma/vk_mem_alloc.h COPYONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/include/vma/vk_mem_alloc.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/vma)

add_subdirectory(source)

if(BUILD_TESTING)
    add_subdirectory(test/unit)
endif()

if(VKW_ENABLE_EXAMPLE_BUILD)
    message(STATUS "Building examples...")
    add_subdirectory(test/examples)
endif()

include(cmake/generate_export_configuration.cmake)

if(VKW_ENABLE_API_CHECKS)
    add_subdirectory(test/api)
endif()
