{
  description = "TFX Redux, a native reconstruction of TFX 2.05";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";

  outputs = { self, nixpkgs }:
    let
      forLinux = nixpkgs.lib.genAttrs [ "x86_64-linux" "aarch64-linux" ];
    in {
      packages = forLinux (system:
        let
          pkgs = nixpkgs.legacyPackages.${system};
          # Libraries that are loaded by name at run time.
          runtimeLibraries = with pkgs; [
            alsa-lib libpulseaudio                # Miniaudio's Linux backends.
            libglvnd libuuid vulkan-loader        # SteamVR's OpenXR runtime does not bring these.
          ];
          source = name: url: sha256:
            let archive = pkgs.fetchurl { inherit url sha256; };
            in "-DFETCHCONTENT_SOURCE_DIR_${name}=${pkgs.runCommand "tfx-${nixpkgs.lib.toLower name}-source" {} ''
              mkdir -p "$out"
              tar -xzf ${archive} --strip-components=1 -C "$out"
            ''}";
          cmakeFlags = [
            "-DTFX_USE_SYSTEM_GLFW=ON"
            "-DFETCHCONTENT_FULLY_DISCONNECTED=ON"
            # Match the revisions and archive hashes in cmake/dependencies.cmake.
            (source "MINIAUDIO"
              "https://codeload.github.com/mackron/miniaudio/tar.gz/f40cf03f80cdb7e741d43e53b7e706e8c1394bcf"
              "412326cf55133404cbfb81ec8974b10149dc68732ce5bdeee8ba9cfc2695d646")
            (source "MUNT"
              "https://codeload.github.com/munt/munt/tar.gz/5ee078a761d35cdd3d27000b551c12d11df6a60b"
              "f2c0885a6a9b40329019424afddf800d53b4a85b2f8d23658a246d2883201b0c")
            (source "DOSBOX_OPL"
              "https://codeload.github.com/dosbox-staging/dosbox-staging/tar.gz/e164e788f9819d5ab898d705f863e2046baf8b03"
              "efed2dc8c2807503352e817f3160dcad6236824ba4f16347a260bb9293965c50")
            (source "NUKED_SC55"
              "https://codeload.github.com/jcmoyer/Nuked-SC55/tar.gz/f3464753f64a7da5f5fd3a96fd72197628369589"
              "241cf3ebc1022ce5a519d42b6c318e3c8a8359994e7598227d5e4af050542a76")
            (source "QSOUND"
              "https://codeload.github.com/Lost-Engines/qsound-cpp/tar.gz/0e8bd213333af28a8b6eda9e8dafd30b5d09f577"
              "4710bf3e4c2cde8f177cd7f37911cecfde1e92ffd1ee1c8f788c2e2b535e69c7")
          ];
        in {
          default = pkgs.gcc16Stdenv.mkDerivation {
            pname = "tfx-redux";
            version = "0.1.0";
            src = nixpkgs.lib.fileset.toSource {
              root = ./.;
              # Leave out the Nix files so editing them does not force a full rebuild.
              fileset = nixpkgs.lib.fileset.difference ./.
                (nixpkgs.lib.fileset.unions [ ./captures ./flake.nix ./flake.lock ./nix ]);
            };
            nativeBuildInputs = with pkgs; [ cmake ninja makeWrapper ];
            buildInputs = with pkgs; [ boost glfw libglvnd libx11 openxr-loader ];
            inherit cmakeFlags;
            doCheck = true;
            CTEST_OUTPUT_ON_FAILURE = 1;
            postInstall = ''
              mkdir -p "$out/bin"
              mv "$out/tfx" "$out/bin/tfx"
              wrapProgram "$out/bin/tfx" \
                --prefix LD_LIBRARY_PATH : "${nixpkgs.lib.makeLibraryPath runtimeLibraries}"
              wrapProgram "$out/scripts/fetch-assets.sh" \
                --prefix PATH : "${nixpkgs.lib.makeBinPath (with pkgs; [ coreutils curl unzip ])}"
            '';
            passthru = { inherit runtimeLibraries; };
            meta.mainProgram = "tfx";
          };
        });

      devShells = forLinux (system: {
        default = import ./nix/devshell.nix {
          pkgs = nixpkgs.legacyPackages.${system};
          package = self.packages.${system}.default;
        };
      });

      checks = forLinux (system: { inherit (self.packages.${system}) default; });
    };
}
