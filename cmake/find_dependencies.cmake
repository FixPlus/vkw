# Shared by the build and the installed package configuration.
# Keep the FindBoost fallback for SDKs without BoostConfig.cmake.
if(POLICY CMP0167)
    cmake_policy(SET CMP0167 OLD)
endif()
include(CMakeFindDependencyMacro)
find_dependency(Boost 1.91 REQUIRED)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    if(vkw_XLIB_ENABLED)
        find_dependency(X11 REQUIRED)
    endif()
    if(vkw_XCB_ENABLED AND NOT TARGET vkw::xcb)
        find_path(VKW_XCB_INCLUDE_DIR NAMES xcb/xcb.h REQUIRED)
        find_library(VKW_XCB_LIBRARY NAMES xcb REQUIRED)
        add_library(vkw::xcb UNKNOWN IMPORTED)
        set_target_properties(vkw::xcb PROPERTIES
                IMPORTED_LOCATION "${VKW_XCB_LIBRARY}"
                INTERFACE_INCLUDE_DIRECTORIES "${VKW_XCB_INCLUDE_DIR}")
    endif()
endif()
