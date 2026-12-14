# A distribution may install the registry and layer manifests in different
# prefixes. Cache variables override SDK defaults without relying on VULKAN_SDK.
find_path(VULKAN_REGISTRY_LOCATION NAMES vk.xml
        HINTS "$ENV{VULKAN_REGISTRY_LOCATION}"
              "$ENV{VULKAN_SDK}/share/vulkan/registry"
              ${Vulkan_INCLUDE_DIRS}/../share/vulkan/registry
        PATH_SUFFIXES share/vulkan/registry REQUIRED)

if(WIN32)
    set(_vkw_layer_default "$ENV{VULKAN_SDK}/Bin")
else()
    set(_vkw_layer_default "$ENV{VULKAN_SDK}/share/vulkan/explicit_layer.d")
endif()
if(DEFINED ENV{VULKAN_LAYER_DESC_LOCATION})
    set(_vkw_layer_default "$ENV{VULKAN_LAYER_DESC_LOCATION}")
endif()
set(VULKAN_LAYER_DESC_LOCATION "${_vkw_layer_default}" CACHE PATH
        "Directory containing Vulkan layer JSON manifests")
if(NOT IS_DIRECTORY "${VULKAN_LAYER_DESC_LOCATION}")
    message(FATAL_ERROR "Set VULKAN_LAYER_DESC_LOCATION to a Vulkan layer manifest directory")
endif()

file(MAKE_DIRECTORY "${VKW_GENERATED_DIR}")
set(VKW_GENERATOR_RUNNER "${CMAKE_CURRENT_LIST_DIR}/run_generator.cmake")

function(vkw_generate_headers_with_args script_name header_name input_directory)
    if(script_name STREQUAL "generate_layer_map.py")
        file(GLOB _inputs CONFIGURE_DEPENDS "${input_directory}/*.json")
    else()
        set(_inputs "${input_directory}/vk.xml")
    endif()
    add_custom_command(OUTPUT "${VKW_GENERATED_DIR}/${header_name}"
            COMMAND "${CMAKE_COMMAND}"
                "-DPYTHON_EXECUTABLE=${Python3_EXECUTABLE}"
                "-DSCRIPT=${PROJECT_SOURCE_DIR}/scripts/${script_name}"
                "-DINPUT_DIRECTORY=${input_directory}"
                "-DOUTPUT=${VKW_GENERATED_DIR}/${header_name}"
                -P "${VKW_GENERATOR_RUNNER}"
            DEPENDS "${PROJECT_SOURCE_DIR}/scripts/${script_name}"
                    "${VKW_GENERATOR_RUNNER}" ${_inputs}
            VERBATIM)
    list(APPEND VKW_GENERATED_HEADERS "${VKW_GENERATED_DIR}/${header_name}")
    set(VKW_GENERATED_HEADERS ${VKW_GENERATED_HEADERS} PARENT_SCOPE)
endfunction()

macro(vkw_generate_headers script_name header_name)
    vkw_generate_headers_with_args(${script_name} ${header_name} "${VULKAN_REGISTRY_LOCATION}")
endmacro()
