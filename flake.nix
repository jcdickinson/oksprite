{
  description = "Oksprite built from the current checkout";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
    self.submodules = true;
  };

  outputs =
    { self, nixpkgs }:
    let
      supportedSystems = [
        "aarch64-linux"
        "x86_64-linux"
      ];
      forAllSystems = nixpkgs.lib.genAttrs supportedSystems;
      pkgsFor = system:
        import nixpkgs {
          inherit system;
          config.allowUnfree = true;
        };
      okspriteFor = system:
        (pkgsFor system).aseprite.overrideAttrs (previous: {
          pname = "oksprite";
          version = "local";
          src = self;
          patches = [ ];
          postPatch = ''
            substituteInPlace src/ver/CMakeLists.txt \
              --replace-fail '"1.x-dev"' '"local"'
          '';
          meta = previous.meta // {
            description = "A lazy cosmetic fork of Aseprite";
            mainProgram = "oksprite";
          };
        });
    in
    {
      packages = forAllSystems (
        system:
        rec {
          oksprite = okspriteFor system;

          default = oksprite;
        }
      );

      devShells = forAllSystems (
        system:
        let
          pkgs = pkgsFor system;
          oksprite = okspriteFor system;
          cmakeFlags = pkgs.lib.escapeShellArgs (
            oksprite.cmakeFlags
            ++ [
              "-DCMAKE_BUILD_TYPE=RelWithDebInfo"
              "-DENABLE_CCACHE=ON"
            ]
          );
          buildOksprite = pkgs.writeShellApplication {
            name = "build-oksprite";
            runtimeInputs = [
              pkgs.cmake
              pkgs.ninja
            ];
            text = ''
              build_dir="''${ASEPRITE_BUILD_DIR:-build}"

              cmake -S . -B "$build_dir" -G Ninja ${cmakeFlags}
              cmake --build "$build_dir" --target aseprite -- "$@"

              echo "Built $build_dir/bin/oksprite"
            '';
          };
        in
        {
          default = pkgs.mkShell.override { stdenv = pkgs.clangStdenv; } {
            inputsFrom = [ oksprite ];
            packages = [
              buildOksprite
              pkgs.ccache
              pkgs.git
            ];

            shellHook = ''
              echo "Run build-oksprite to build Oksprite incrementally in ./build."
            '';
          };
        }
      );
    };
}
