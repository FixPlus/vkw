{
  lib,
  stdenv,
  cmake,
  ninja,
  python3,
  boost191,
  gtest,
  spirv-tools,
  swiftshader,
  vulkan-headers,
  vulkan-loader,
  vulkan-memory-allocator,
  vulkan-validation-layers,
  libx11,
  libxcb,
  enableExceptions ? true,
  enableReferenceGuard ? false,
  enableTests ? true,
  enableApiChecks ? enableTests,
  enableXlib ? true,
  enableXcb ? true,
  enableExamples ? false,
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
      ../test
      ../nix/tests/api
      ../external/SPIRV-Reflect/spirv_reflect.c
      ../external/SPIRV-Reflect/spirv_reflect.h
      ../external/SPIRV-Reflect/include
    ];
  };

  strictDeps = true;
  nativeBuildInputs = [ cmake ninja python3 (lib.getBin spirv-tools) ];
  buildInputs = [ spirv-tools vulkan-memory-allocator ] ++ lib.optional enableTests gtest;
  # These dependencies are referenced by the installed public headers/targets.
  propagatedBuildInputs = [ boost191 vulkan-headers vulkan-loader ]
    ++ lib.optional enableXlib libx11 ++ lib.optional enableXcb libxcb;

  # Canonical assembly and embedded words must agree; tools are pinned inputs.
  preConfigure = ''
    python3 scripts/regenerate_shaders.py --check
  '';

  cmakeFlags = [
    (lib.cmakeBool "BUILD_TESTING" enableTests)
    (lib.cmakeBool "VKW_ENABLE_API_CHECKS" enableApiChecks)
    (lib.cmakeBool "VKW_ENABLE_XLIB" enableXlib)
    (lib.cmakeBool "VKW_ENABLE_XCB" enableXcb)
    (lib.cmakeBool "VKW_ENABLE_EXCEPTIONS" enableExceptions)
    (lib.cmakeBool "VKW_ENABLE_REFERENCE_GUARD" enableReferenceGuard)
    (lib.cmakeBool "VKW_ENABLE_EXAMPLE_BUILD" enableExamples)
    (lib.cmakeFeature "CMAKE_INSTALL_LIBDIR" "lib")
    (lib.cmakeFeature "VULKAN_REGISTRY_LOCATION" "${vulkan-headers}/share/vulkan/registry")
    (lib.cmakeFeature "VULKAN_LAYER_DESC_LOCATION" "${vulkan-validation-layers}/share/vulkan/explicit_layer.d")
  ] ++ lib.optionals enableTests [
    (lib.cmakeBool "VKW_TEST_VALIDATION" true)
    (lib.cmakeFeature "VKW_TEST_VALIDATION_LAYER_PATH" "${vulkan-validation-layers}/share/vulkan/explicit_layer.d")
    (lib.cmakeFeature "VKW_TEST_SWIFTSHADER_ICD" "${swiftshader}/share/vulkan/icd.d/vk_swiftshader_icd.json")
  ];

  doCheck = (enableTests || enableExamples) && stdenv.buildPlatform.canExecute stdenv.hostPlatform;
  checkPhase = ''
    runHook preCheck
    # Tests run before postFixup adds the installed runtime's loader RPATH.
    export LD_LIBRARY_PATH=${lib.makeLibraryPath [ vulkan-loader ]}''${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}
    ${lib.optionalString enableTests "ctest --output-on-failure --no-tests=error"}
    ${lib.optionalString enableExamples ''
      export VK_DRIVER_FILES=${swiftshader}/share/vulkan/icd.d/vk_swiftshader_icd.json
      ./test/examples/hello_world
      ./test/examples/compute
      ./test/examples/offscreen_render build/offscreen.ppm
    ''}
    runHook postCheck
  '';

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
