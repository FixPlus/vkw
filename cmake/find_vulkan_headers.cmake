# vkw loads Vulkan dynamically. A header-only installation is sufficient and
# avoids requiring a target loader/import library when cross-compiling.
find_package(VulkanHeaders ${VKW_REQUIRED_VULKAN_VERSION} CONFIG QUIET)
if(VulkanHeaders_FOUND)
    get_target_property(Vulkan_INCLUDE_DIRS Vulkan::Headers INTERFACE_INCLUDE_DIRECTORIES)
    set(Vulkan_VERSION "${VulkanHeaders_VERSION}")
else()
    # LunarG SDKs without VulkanHeadersConfig.cmake still work through FindVulkan.
    find_dependency(Vulkan ${VKW_REQUIRED_VULKAN_VERSION} REQUIRED)
endif()
