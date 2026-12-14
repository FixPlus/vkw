# Shared by the build and the installed package configuration.
# Keep the FindBoost fallback for SDKs without BoostConfig.cmake.
if(POLICY CMP0167)
    cmake_policy(SET CMP0167 OLD)
endif()
include(CMakeFindDependencyMacro)
find_dependency(Boost 1.91 REQUIRED)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_dependency(X11 REQUIRED COMPONENTS xcb)
endif()
