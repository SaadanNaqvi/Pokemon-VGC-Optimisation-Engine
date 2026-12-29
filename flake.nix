
{
  description = "Pokemon VGC Optimisation Engine";

  inputs = {
    nixpkgs.url = "https://flakehub.com/f/NixOS/nixpkgs/0";
  };

  outputs = { self, nixpkgs }:
    let
      systems = [
        "aarch64-darwin"
        "x86_64-darwin"
        "aarch64-linux"
        "x86_64-linux"
      ];

      forAllSystems = nixpkgs.lib.genAttrs systems;
    in {
      devShells = forAllSystems (system:
        let
          pkgs = import nixpkgs { inherit system; };
        in {
          default = pkgs.mkShell.override {
            stdenv = pkgs.llvmPackages.stdenv;
          } {
            nativeBuildInputs = with pkgs; [
              cmake
              ninja
              nodejs_22
              pkg-config
              llvmPackages.clang-tools
              llvmPackages.lldb
              git
              cpr
              nlohmann_json
            ];

            buildInputs = with pkgs; [
              gtest
              gbenchmark
              nlohmann_json
            ];

            shellHook = ''
              echo "Pokemon VGC Optimisation Engine"
              echo "C++ Development Environment"
              clang++ --version | head -n 1
            '';
          };
        });
    };
}
