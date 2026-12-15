{
  description = "vkw Vulkan API wrapper: Linux packages and Windows MSVC cross-build";

  # Nix >= 2.27 includes the pinned SPIRV-Reflect submodule automatically.
  inputs.self.submodules = true;
  # Pin the revision in the URL so the first evaluation is reproducible even
  # before flake.lock is generated. This revision provides Boost 1.91.
  inputs.nixpkgs.url = "github:NixOS/nixpkgs/a349d4b3ce421fa2a68b233bf13609665ebf0884";

  outputs = { self, nixpkgs }:
    let
      systems = [ "x86_64-linux" "aarch64-linux" ];
      forAllSystems = nixpkgs.lib.genAttrs systems;
      pkgsFor = system: import nixpkgs { inherit system; };
      # The pinned Linux ICD is marked as requiring an executable stack (from
      # bundled assembly). Modern glibc rejects dlopen of it. Keep the cached
      # build, clear that flag, and point a test-only manifest at the copy.
      swiftshaderTestDriverFor = pkgs: pkgs.runCommand "swiftshader-tests-${pkgs.swiftshader.version}" {
        nativeBuildInputs = [ pkgs.patchelfUnstable pkgs.jq ];
      } ''
        install -Dm755 ${pkgs.swiftshader}/lib/libvk_swiftshader.so "$out/lib/libvk_swiftshader.so"
        ${pkgs.patchelfUnstable}/bin/patchelf --clear-execstack "$out/lib/libvk_swiftshader.so"
        mkdir -p "$out/share/vulkan/icd.d"
        jq --arg driver "$out/lib/libvk_swiftshader.so" '.ICD.library_path = $driver' \
          ${pkgs.swiftshader}/share/vulkan/icd.d/vk_swiftshader_icd.json \
          > "$out/share/vulkan/icd.d/vk_swiftshader_icd.json"
      '';
      packageFor = pkgs: pkgs.callPackage ./nix/package.nix {
        swiftshader = swiftshaderTestDriverFor pkgs;
      };
      # Reading this flag requires --impure. Linux-only builds remain pure and
      # never accept or download the Microsoft SDK on the user's behalf.
      msvcLicenseAccepted = builtins.getEnv "VKW_ACCEPT_MSVC_LICENSE" == "1";
      withWindows = system: msvcLicenseAccepted && system == "x86_64-linux";
      windowsPackageFor = system:
        let
          pkgs = import nixpkgs {
            inherit system;
            config = {
              microsoftVisualStudioLicenseAccepted = msvcLicenseAccepted;
              allowUnfreePredicate = pkg: builtins.elem (nixpkgs.lib.getName pkg) [
                "win-sdk" "xwin-fetch-msvc"
              ];
            };
          };
        in pkgs.callPackage ./nix/windows-msvc.nix {
          inherit (self.packages.${system}.vkw) src version;
        };
      consumerCheck = pkgs: package: exceptions: referenceGuard:
        pkgs.stdenv.mkDerivation {
          pname = "vkw-installed-consumer-check";
          inherit (package) version;
          src = ./nix/tests;
          nativeBuildInputs = [ pkgs.cmake pkgs.ninja ];
          buildInputs = [ package ];
          cmakeFlags = [
            (pkgs.lib.cmakeBool "VKW_EXPECT_EXCEPTIONS" exceptions)
            (pkgs.lib.cmakeBool "VKW_EXPECT_REFERENCE_GUARD" referenceGuard)
          ];
          doCheck = true;
          checkPhase = ''
            runHook preCheck
            ctest --output-on-failure
            runHook postCheck
          '';
          installPhase = ''
            touch "$out"
          '';
        };
    in
    {
      packages = forAllSystems (system:
        let vkw = packageFor (pkgsFor system);
        in { inherit vkw; default = vkw; }
        // nixpkgs.lib.optionalAttrs (withWindows system) {
          vkw-windows-msvc = windowsPackageFor system;
        });

      overlays.default = final: _prev: { vkw = packageFor final; };

      devShells = forAllSystems (system:
        let
          pkgs = pkgsFor system;
          vkw = self.packages.${system}.vkw;
        in {
          default = pkgs.mkShell {
            inputsFrom = [ vkw ];
            packages = [ pkgs.clang-tools ];
            VULKAN_REGISTRY_LOCATION = "${pkgs.vulkan-headers}/share/vulkan/registry";
            VULKAN_LAYER_DESC_LOCATION = "${pkgs.vulkan-validation-layers}/share/vulkan/explicit_layer.d";
            VKW_TEST_SWIFTSHADER_ICD = "${swiftshaderTestDriverFor pkgs}/share/vulkan/icd.d/vk_swiftshader_icd.json";
            shellHook = ''
              export LD_LIBRARY_PATH=${pkgs.lib.makeLibraryPath [ pkgs.vulkan-loader ]}''${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}
            '';
          };
        });

      checks = forAllSystems (system:
        let
          pkgs = pkgsFor system;
          vkw = self.packages.${system}.vkw;
        in {
          package = vkw;
          examples = vkw.override {
            enableTests = false;
            enableApiChecks = false;
            enableExamples = true;
          };
          backend-xlib = consumerCheck pkgs (vkw.override {
            enableTests = false; enableApiChecks = true;
            enableXlib = true; enableXcb = false;
          }) true false;
          backend-xcb = consumerCheck pkgs (vkw.override {
            enableTests = false; enableApiChecks = true;
            enableXlib = false; enableXcb = true;
          }) true false;
          backend-headless = consumerCheck pkgs (vkw.override {
            enableTests = false; enableApiChecks = true;
            enableXlib = false; enableXcb = false;
          }) true false;
          api-exceptions-guard = consumerCheck pkgs (vkw.override {
            enableExceptions = true;
            enableReferenceGuard = true;
            enableTests = false;
            enableApiChecks = true;
          }) true true;
          api-no-exceptions-no-guard = consumerCheck pkgs (vkw.override {
            enableExceptions = false;
            enableReferenceGuard = false;
            enableTests = false;
            enableApiChecks = true;
          }) false false;
          installed-consumer = consumerCheck pkgs vkw true false;
          options = consumerCheck pkgs (vkw.override {
            enableExceptions = false;
            enableReferenceGuard = true;
          }) false true;
        } // nixpkgs.lib.optionalAttrs (withWindows system) {
          windows-msvc = self.packages.${system}.vkw-windows-msvc;
        });
    };
}
