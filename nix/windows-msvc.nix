{
  lib,
  stdenvNoCC,
  replaceVars,
  cmake,
  ninja,
  python3,
  llvmPackages,
  windows,
  boost191,
  gtest,
  spirv-tools,
  swiftshader,
  spirv-headers,
  vulkan-headers,
  vulkan-memory-allocator,
  vulkan-validation-layers,
  src,
  version,
  enableExceptions ? true,
  enableReferenceGuard ? false,
}:

let
  # This SDK and its download manifests/hashes come from the pinned Nixpkgs.
  # The caller must explicitly enable microsoftVisualStudioLicenseAccepted.
  windowsSdk = windows.sdk;
  toolchain = replaceVars ./windows-msvc-toolchain.cmake.in {
    clangCl = "${llvmPackages.clang-unwrapped}/bin/clang-cl";
    lldLink = "${llvmPackages.lld}/bin/lld-link";
    llvmLib = "${llvmPackages.llvm}/bin/llvm-lib";
    llvmRc = "${llvmPackages.llvm}/bin/llvm-rc";
    llvmMt = "${llvmPackages.llvm}/bin/llvm-mt";
    windowsSdk = toString windowsSdk;
  };

  commonFlags = lib.escapeShellArgs [
    "-DCMAKE_TOOLCHAIN_FILE=${toolchain}"
    "-DCMAKE_BUILD_TYPE=Release"
    "-DCMAKE_INSTALL_LIBDIR=lib"
    "-DPython3_EXECUTABLE=${python3}/bin/python3"
  ];
  headerFlags = lib.escapeShellArgs [
    # These are platform-independent headers, never Linux object libraries.
    "-DBoost_NO_BOOST_CMAKE=ON"
    "-DBoost_INCLUDE_DIR=${lib.getDev boost191}/include"
    "-DVulkanHeaders_DIR=${vulkan-headers}/share/cmake/VulkanHeaders"
  ];

  mkMsvcDerivation = attrs: stdenvNoCC.mkDerivation ({
    strictDeps = true;
    nativeBuildInputs = [ cmake ninja python3 ];
    # Configure/build/install explicitly with a Windows toolchain. The ordinary
    # Linux CMake/Ninja/fixup hooks must not process the target binaries.
    dontUseCmakeConfigure = true;
    dontUseNinjaBuild = true;
    dontUseNinjaInstall = true;
    dontFixup = true;
    buildPhase = ''
      runHook preBuild
      cmake --build build-msvc --parallel "$NIX_BUILD_CORES"
      runHook postBuild
    '';
    installPhase = ''
      runHook preInstall
      cmake --install build-msvc
      runHook postInstall
    '';
  } // attrs);

  # Static try-compiles cannot reliably probe pthread linkage for this target.
  # GoogleTest uses its native Windows threading implementation instead.
  gtestMsvc = mkMsvcDerivation {
    pname = "gtest-windows-msvc";
    inherit (gtest) src version;
    configurePhase = ''
      runHook preConfigure
      unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS
      cmake -S . -B build-msvc -G Ninja ${commonFlags} \
        -DCMAKE_INSTALL_PREFIX="$out" \
        -DBUILD_SHARED_LIBS=OFF \
        -DBUILD_GMOCK=OFF \
        -DINSTALL_GTEST=ON \
        -Dgtest_force_shared_crt=ON \
        -Dgtest_disable_pthreads=ON
      runHook postConfigure
    '';
  };

  # Use the same pinned driver source as the Linux tests, rebuilt for Windows.
  swiftshaderMsvc = mkMsvcDerivation {
    pname = "swiftshader-windows-msvc";
    inherit (swiftshader) src version postPatch;
    # llvm-rc invokes clang for preprocessing the Windows version resource.
    nativeBuildInputs = [ cmake ninja python3 llvmPackages.clang-unwrapped ];
    configurePhase = ''
      runHook preConfigure
      unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS
      cmake -S . -B build-msvc -G Ninja ${commonFlags} \
        -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
        "-DCMAKE_RC_FLAGS=-I${windowsSdk}/sdk/include/um -I${windowsSdk}/sdk/include/shared -I${windowsSdk}/sdk/include/ucrt" \
        -DSWIFTSHADER_BUILD_TESTS=OFF \
        -DSWIFTSHADER_BUILD_BENCHMARKS=OFF \
        -DSWIFTSHADER_WARNINGS_AS_ERRORS=OFF \
        -DMARL_BUILD_TESTS=OFF \
        -DMARL_BUILD_EXAMPLES=OFF
      runHook postConfigure
    '';
    buildPhase = ''
      runHook preBuild
      cmake --build build-msvc --target vk_swiftshader --parallel "$NIX_BUILD_CORES"
      runHook postBuild
    '';
    installPhase = ''
      runHook preInstall
      mkdir -p "$out/bin" "$out/share/licenses/swiftshader"
      cp build-msvc/Windows/*vk_swiftshader.dll "$out/bin/"
      cp build-msvc/Windows/vk_swiftshader_icd.json "$out/bin/"
      cp LICENSE.txt "$out/share/licenses/swiftshader/"
      runHook postInstall
    '';
  };

  spirvToolsMsvc = mkMsvcDerivation {
    pname = "spirv-tools-windows-msvc";
    inherit (spirv-tools) src version;
    configurePhase = ''
      runHook preConfigure
      unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS
      cmake -S . -B build-msvc -G Ninja ${commonFlags} \
        -DCMAKE_INSTALL_PREFIX="$out" \
        -DSPIRV-Headers_SOURCE_DIR=${spirv-headers} \
        -DSPIRV_SKIP_TESTS=ON \
        -DSPIRV_SKIP_EXECUTABLES=ON \
        -DSPIRV_WERROR=OFF \
        -DSPIRV_TOOLS_BUILD_STATIC=ON \
        -DBUILD_SHARED_LIBS=OFF
      runHook postConfigure
    '';
  };
in
mkMsvcDerivation {
  pname = "vkw-windows-msvc";
  inherit src version;
  outputs = [ "out" "tests" ];

  configurePhase = ''
    runHook preConfigure
    unset CC CXX CFLAGS CXXFLAGS CPPFLAGS LDFLAGS
    cmake -S . -B build-msvc -G Ninja ${commonFlags} ${headerFlags} \
      -DCMAKE_INSTALL_PREFIX="$out" \
      "-DCMAKE_PREFIX_PATH=${spirvToolsMsvc};${gtestMsvc}" \
      -DBUILD_TESTING=ON \
      -DVKW_TEST_SWIFTSHADER_ICD=${swiftshaderMsvc}/bin/vk_swiftshader_icd.json \
      -DVKW_VMA_INCLUDE_DIR=${vulkan-memory-allocator}/include \
      -DVULKAN_REGISTRY_LOCATION=${vulkan-headers}/share/vulkan/registry \
      -DVULKAN_LAYER_DESC_LOCATION=${vulkan-validation-layers}/share/vulkan/explicit_layer.d \
      ${lib.cmakeBool "VKW_ENABLE_EXCEPTIONS" enableExceptions} \
      ${lib.cmakeBool "VKW_ENABLE_REFERENCE_GUARD" enableReferenceGuard} \
      -DVKW_ENABLE_EXAMPLE_BUILD=OFF
    runHook postConfigure
  '';

  installPhase = ''
    runHook preInstall
    cmake --install build-msvc
    # Keep runnable tests separate from the library's distributable output.
    mkdir -p "$tests/bin"
    cp build-msvc/bin/vkw_unit_tests.exe "$tests/bin/"
    cp "$out/bin/vkwrt.dll" "$tests/bin/"
    cp ${swiftshaderMsvc}/bin/* "$tests/bin/"
    cp -R ${swiftshaderMsvc}/share "$tests/"
    cp test/unit/CTestTestfile.cmake "$tests/CTestTestfile.cmake"
    runHook postInstall
  '';

  # Link an executable against the installed import library and exported CMake
  # target. Do not execute it on Linux: native Windows testing is still needed.
  doInstallCheck = true;
  installCheckPhase = ''
    runHook preInstallCheck
    test -s "$out/bin/vkwrt.dll"
    test -s "$out/lib/vkwrt.lib"
    cmake -S ${./tests} -B consumer-msvc -G Ninja ${commonFlags} ${headerFlags} \
      -Dvkw_DIR="$out/lib/cmake/vkw" \
      ${lib.cmakeBool "VKW_EXPECT_EXCEPTIONS" enableExceptions} \
      ${lib.cmakeBool "VKW_EXPECT_REFERENCE_GUARD" enableReferenceGuard}
    cmake --build consumer-msvc --parallel "$NIX_BUILD_CORES"
    ${llvmPackages.llvm}/bin/llvm-readobj --file-headers --coff-imports "$out/bin/vkwrt.dll"
    runHook postInstallCheck
  '';

  passthru = {
    inherit toolchain spirvToolsMsvc gtestMsvc swiftshaderMsvc;
    targetTriple = "x86_64-pc-windows-msvc";
  };

  meta = {
    description = "vkw Windows x64 DLL and import library, cross-built with the MSVC ABI";
    homepage = "https://github.com/FixPlus/vkw";
    license = lib.licenses.mit;
    # This describes where Nix runs the builder, rather than the output ABI.
    platforms = [ "x86_64-linux" ];
  };
}
