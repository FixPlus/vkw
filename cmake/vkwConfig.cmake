@PACKAGE_INIT@

set(vkw_XLIB_ENABLED @VKW_ENABLE_XLIB@)
set(vkw_XCB_ENABLED @VKW_ENABLE_XCB@)
set(vkw_SANITIZERS_ENABLED @VKW_ENABLE_SANITIZERS@)
include("${CMAKE_CURRENT_LIST_DIR}/find_dependencies.cmake")
# Generated declarations require at least the Vulkan headers used at build time.
set(VKW_REQUIRED_VULKAN_VERSION @Vulkan_VERSION@)
include("${CMAKE_CURRENT_LIST_DIR}/find_vulkan_headers.cmake")
unset(VKW_REQUIRED_VULKAN_VERSION)
include("${CMAKE_CURRENT_LIST_DIR}/vkwTargets.cmake")
check_required_components(vkw)
