include("${CMAKE_CURRENT_LIST_DIR}/find_dependencies.cmake")
set(VKW_REQUIRED_VULKAN_VERSION 1.4.328)
include("${CMAKE_CURRENT_LIST_DIR}/find_vulkan_headers.cmake")
unset(VKW_REQUIRED_VULKAN_VERSION)

if(NOT WIN32 AND NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR "vkw currently supports Windows and Linux")
endif()

find_package(Python3 3.10 REQUIRED COMPONENTS Interpreter)
find_package(Threads REQUIRED)
find_path(VKW_VMA_INCLUDE_DIR NAMES vk_mem_alloc.h
        HINTS ${Vulkan_INCLUDE_DIRS} PATH_SUFFIXES vma REQUIRED)

# Prefer upstream targets: these carry their own transitive dependencies.
find_package(SPIRV-Tools CONFIG QUIET)
find_package(SPIRV-Tools-opt CONFIG QUIET)
find_package(SPIRV-Tools-link CONFIG QUIET)

add_library(VKW_SPIRV_TOOLS INTERFACE)
if(TARGET SPIRV-Tools-link)
    target_link_libraries(VKW_SPIRV_TOOLS INTERFACE SPIRV-Tools-link)
else()
    # Some LunarG SDKs do not provide discoverable CMake configs. Locate each
    # library independently, including per-configuration MSVC debug libraries.
    function(vkw_import_spirv_library suffix library_name)
        find_library(VKW_SPIRV_${suffix}_RELEASE NAMES ${library_name}
                HINTS "$ENV{VULKAN_SDK}/Lib" "$ENV{VULKAN_SDK}/lib")
        find_library(VKW_SPIRV_${suffix}_DEBUG NAMES ${library_name}d
                HINTS "$ENV{VULKAN_SDK}/Lib" "$ENV{VULKAN_SDK}/lib")
        if(NOT VKW_SPIRV_${suffix}_RELEASE AND NOT VKW_SPIRV_${suffix}_DEBUG)
            message(FATAL_ERROR "Could not find ${library_name}")
        endif()
        add_library(VKW_SPIRV_${suffix} UNKNOWN IMPORTED)
        if(VKW_SPIRV_${suffix}_RELEASE)
            set_target_properties(VKW_SPIRV_${suffix} PROPERTIES
                    IMPORTED_LOCATION "${VKW_SPIRV_${suffix}_RELEASE}"
                    IMPORTED_LOCATION_RELEASE "${VKW_SPIRV_${suffix}_RELEASE}")
        else()
            set_property(TARGET VKW_SPIRV_${suffix} PROPERTY
                    IMPORTED_LOCATION "${VKW_SPIRV_${suffix}_DEBUG}")
        endif()
        if(VKW_SPIRV_${suffix}_DEBUG)
            set_property(TARGET VKW_SPIRV_${suffix} PROPERTY
                    IMPORTED_LOCATION_DEBUG "${VKW_SPIRV_${suffix}_DEBUG}")
        endif()
    endfunction()

    vkw_import_spirv_library(BASE SPIRV-Tools)
    vkw_import_spirv_library(OPT SPIRV-Tools-opt)
    vkw_import_spirv_library(LINK SPIRV-Tools-link)
    find_path(VKW_SPIRV_INCLUDE_DIR NAMES spirv-tools/linker.hpp
            HINTS ${Vulkan_INCLUDE_DIRS} REQUIRED)
    target_include_directories(VKW_SPIRV_TOOLS INTERFACE "${VKW_SPIRV_INCLUDE_DIR}")
    target_link_libraries(VKW_SPIRV_TOOLS INTERFACE
            VKW_SPIRV_LINK VKW_SPIRV_OPT VKW_SPIRV_BASE Threads::Threads)
endif()
