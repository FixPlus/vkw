include(../cmake/generate_headers.cmake)

vkw_generate_headers(generate_headers.py SymbolTable.inc)
vkw_generate_headers(generate_device_feature_map.py DeviceFeatures.inc)
vkw_generate_headers(generate_type_constructors.py VulkanTypeTraits.inc)
vkw_generate_headers_with_args(generate_layer_map.py LayerMap.inc "${VULKAN_LAYER_DESC_LOCATION}")

install(FILES ${VKW_GENERATED_HEADERS} DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/vkw)

# Runtime shared library.
add_library(${VKW_RUNTIME_LIB} SHARED Runtime.cpp VmaImplementation.cpp ${PROJECT_SOURCE_DIR}/external/SPIRV-Reflect/spirv_reflect.c)
set_target_properties(${VKW_RUNTIME_LIB} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${VKW_PROJECT_BIN}"
        CXX_VISIBILITY_PRESET hidden
        C_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON)

target_compile_features(${VKW_RUNTIME_LIB} PUBLIC cxx_std_20)
target_include_directories(${VKW_RUNTIME_LIB} PUBLIC
        $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
        $<BUILD_INTERFACE:${PROJECT_BINARY_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
        PRIVATE "${PROJECT_SOURCE_DIR}/external/SPIRV-Reflect")

# Only owned runtime code receives selected warnings-as-errors. VMA and the
# vendored SPIRV-Reflect implementation keep their upstream/compiler defaults.
set_property(SOURCE Runtime.cpp APPEND PROPERTY COMPILE_OPTIONS ${vkw_warning_flags})

# Generated headers must be ready before consumers compile, too.
target_sources(${VKW_RUNTIME_LIB} PRIVATE ${VKW_GENERATED_HEADERS})
add_custom_target(vkw_generated_headers DEPENDS ${VKW_GENERATED_HEADERS})
add_dependencies(${VKW_RUNTIME_LIB} vkw_generated_headers)

# Explicitly source API headers for IDEs.
file(GLOB VKW_HEADERS "${PROJECT_SOURCE_DIR}/include/vkw/*")
target_sources(${VKW_RUNTIME_LIB} PRIVATE ${VKW_HEADERS})

target_compile_definitions(${VKW_RUNTIME_LIB} PUBLIC
        $<$<BOOL:${VKW_ENABLE_REFERENCE_GUARD}>:VKW_ENABLE_REFERENCE_GUARD>
        $<$<BOOL:${VKW_ENABLE_EXCEPTIONS}>:VKW_ENABLE_EXCEPTIONS>)
if(WIN32)
    target_compile_definitions(${VKW_RUNTIME_LIB} PUBLIC VK_USE_PLATFORM_WIN32_KHR)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    if(VKW_ENABLE_XLIB)
        target_compile_definitions(${VKW_RUNTIME_LIB} PUBLIC VK_USE_PLATFORM_XLIB_KHR)
        target_link_libraries(${VKW_RUNTIME_LIB} PUBLIC X11::X11)
    endif()
    if(VKW_ENABLE_XCB)
        target_compile_definitions(${VKW_RUNTIME_LIB} PUBLIC VK_USE_PLATFORM_XCB_KHR)
        target_link_libraries(${VKW_RUNTIME_LIB} PUBLIC vkw::xcb)
    endif()
endif()

target_link_libraries(${VKW_RUNTIME_LIB} PRIVATE VKW_SPIRV_TOOLS ${CMAKE_DL_LIBS})
target_link_libraries(${VKW_RUNTIME_LIB} PUBLIC Boost::boost Vulkan::Headers)
