{
  lib,
  stdenv,
  cmake,
  ninja,
  python3,
  boost191,
  spirv-tools,
  vulkan-headers,
  vulkan-loader,
  vulkan-memory-allocator,
  vulkan-validation-layers,
  libx11,
  libxcb,
  enableExceptions ? true,
  enableReferenceGuard ? false,
}:

stdenv.mkDerivation {
  pname = "vkw";
  version = "0.0.4";

  # Keep local builds, IDE state and unrelated files out of the store.
  src = lib.fileset.toSource {
    root = ../.;
    fileset = lib.fileset.unions [
      ../CMakeLists.txt
      ../LibraryVersion.inc.in
      ../LICENSE
      ../cmake
      ../include
      ../scripts
      ../source
      ../test/examples
      ../external/SPIRV-Reflect/spirv_reflect.c
      ../external/SPIRV-Reflect/spirv_reflect.h
      ../external/SPIRV-Reflect/include
    ];
  };

  strictDeps = true;
  nativeBuildInputs = [ cmake ninja python3 ];
  buildInputs = [ spirv-tools vulkan-memory-allocator ];
  # These dependencies are referenced by the installed public headers/targets.
  propagatedBuildInputs = [ boost191 vulkan-headers vulkan-loader libx11 libxcb ];

  cmakeFlags = [
    (lib.cmakeBool "VKW_ENABLE_EXCEPTIONS" enableExceptions)
    (lib.cmakeBool "VKW_ENABLE_REFERENCE_GUARD" enableReferenceGuard)
    (lib.cmakeBool "VKW_ENABLE_EXAMPLE_BUILD" false)
    (lib.cmakeFeature "CMAKE_INSTALL_LIBDIR" "lib")
    (lib.cmakeFeature "VULKAN_REGISTRY_LOCATION" "${vulkan-headers}/share/vulkan/registry")
    (lib.cmakeFeature "VULKAN_LAYER_DESC_LOCATION" "${vulkan-validation-layers}/share/vulkan/explicit_layer.d")
  ];

  # dlopen("libvulkan.so.1") is invisible to Nix's automatic ELF dependency
  # discovery. Add the loader after the normal RPATH shrinking step.
  postFixup = ''
    patchelf --add-rpath "${lib.makeLibraryPath [ vulkan-loader ]}" "$out/lib/libvkwrt.so"
  '';

  meta = {
    description = "C++20 Vulkan API wrapper with a C ABI runtime";
    homepage = "https://github.com/FixPlus/vkw";
    license = lib.licenses.mit;
    platforms = [ "x86_64-linux" "aarch64-linux" ];
  };
}
