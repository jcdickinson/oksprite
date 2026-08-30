{
  description = "Aseprite built from the current checkout";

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
      asepriteFor = system:
        (pkgsFor system).aseprite.overrideAttrs {
          version = "local";
          src = self;
          patches = [ ];
          postPatch = ''
            substituteInPlace src/ver/CMakeLists.txt \
              --replace-fail '"1.x-dev"' '"local"'
          '';
        };
    in
    {
      packages = forAllSystems (
        system:
        rec {
          aseprite = asepriteFor system;

          default = aseprite;
        }
      );

      devShells = forAllSystems (
        system:
        let
          pkgs = pkgsFor system;
          aseprite = pkgs.aseprite;
          cmakeFlags = pkgs.lib.escapeShellArgs (
            aseprite.cmakeFlags
            ++ [
              "-DCMAKE_BUILD_TYPE=RelWithDebInfo"
              "-DENABLE_CCACHE=ON"
            ]
          );
          buildAseprite = pkgs.writeShellApplication {
            name = "build-aseprite";
            runtimeInputs = [
              pkgs.cmake
              pkgs.ninja
            ];
            text = ''
              build_dir="''${ASEPRITE_BUILD_DIR:-build}"

              cmake -S . -B "$build_dir" -G Ninja ${cmakeFlags}
              cmake --build "$build_dir" --target aseprite -- "$@"

              echo "Built $build_dir/bin/aseprite"
            '';
          };
        in
        {
          default = pkgs.mkShell.override { stdenv = pkgs.clangStdenv; } {
            inputsFrom = [ aseprite ];
            packages = [
              buildAseprite
              pkgs.ccache
              pkgs.git
            ];

            shellHook = ''
              echo "Run build-aseprite to build Aseprite incrementally in ./build."
            '';
          };
        }
      );
    };
}
