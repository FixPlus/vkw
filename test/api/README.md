Public API checks run by default with BUILD_TESTING and can be requested
independently with -DBUILD_TESTING=OFF -DVKW_ENABLE_API_CHECKS=ON. They require
no GoogleTest and execute no target code. nix/tests applies the same checks to
an installed package through find_package(vkw CONFIG REQUIRED) and vkw::vkwrt.

Every project-owned public .hpp/.h under include/vkw is discovered, including
the generated vkwrt.h. Each translation unit starts with exactly that include.
Imported includes are treated as ordinary headers so compiler diagnostics are
not suppressed. Probes.cpp adds real template instantiations and calls.

The generated LibraryVersion.inc, LayerMap.inc, SymbolTable.inc,
VulkanTypeTraits.inc and DeviceFeatures.inc are context-dependent fragments,
not standalone headers: their owning headers supply namespaces, macros or
classes. Third-party VMA/SPIR-V headers are exercised through Runtime.h.

The Linux flake checks compile all four exception/reference-guard combinations.
Disabling wrapper exceptions does not promise compiler -fno-exceptions support.
