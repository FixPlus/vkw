// Keep third-party implementation outside owned-code warning-as-error policy.
#include <vkw/Runtime.h>
#define VMA_IMPLEMENTATION
#define VMA_STATIC_VULKAN_FUNCTIONS 0
#include <vma/vk_mem_alloc.h>
