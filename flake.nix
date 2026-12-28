{
  description = "Run OpenCode sessions from a first-person office";
  nixConfig = {
    extra-substituters = ["https://cache.froment.software"];
    extra-trusted-public-keys = ["homelab-cache-1:ZaUHSv8slKsAKc9kd0AGI8p1HUjUumfho7ShgUVlnUg="];
  };
  inputs = {
    nixpkgs.url = "https://flakehub.com/f/NixOS/nixpkgs/0.2611";
    git-hooks = {
      url = "https://flakehub.com/f/cachix/git-hooks.nix/0.1";
      inputs.nixpkgs.follows = "nixpkgs";
    };
    trame = {
      url = "github:sachahjkl/trame/8ede3d4845d5f95d6b7852ddce1ea79faca05392";
      inputs.nixpkgs.follows = "nixpkgs";
      inputs.git-hooks.follows = "git-hooks";
    };
    jolt-source = {
      url = "github:jrouwe/JoltPhysics/cf16769bb0ede9c45d57d06068ff0689e9702f5c";
      flake = false;
    };
  };
  outputs = {
    nixpkgs,
    git-hooks,
    trame,
    jolt-source,
    ...
  }: let
    system = "x86_64-linux";
    pkgs = nixpkgs.legacyPackages.${system};
    inherit (pkgs) lib;
    inherit (trame.packages.${system}) formula;
    jolt = pkgs.stdenv.mkDerivation {
      pname = "jolt-superadmin";
      version = "5.7.0";
      src = jolt-source;
      nativeBuildInputs = [pkgs.cmake pkgs.ninja];
      cmakeDir = "../Build";
      cmakeFlags = map (name: lib.cmakeBool name false) [
        "TARGET_UNIT_TESTS"
        "TARGET_HELLO_WORLD"
        "TARGET_PERFORMANCE_TEST"
        "TARGET_SAMPLES"
        "TARGET_VIEWER"
        "GENERATE_DEBUG_SYMBOLS"
        "ENABLE_ALL_WARNINGS"
        "DEBUG_RENDERER_IN_DEBUG_AND_RELEASE"
        "PROFILER_IN_DEBUG_AND_RELEASE"
        "ENABLE_OBJECT_STREAM"
        "INTERPROCEDURAL_OPTIMIZATION"
        "OVERRIDE_CXX_FLAGS"
        "JPH_USE_DX12"
        "JPH_USE_CPU_COMPUTE"
        "JPH_USE_VK"
        "JPH_USE_MTL"
        "USE_SSE4_1"
        "USE_SSE4_2"
        "USE_AVX"
        "USE_AVX2"
        "USE_LZCNT"
        "USE_TZCNT"
        "USE_F16C"
        "USE_FMADD"
      ];
    };
    preCommit = git-hooks.lib.${system}.run {
      src = lib.fileset.toSource {
        root = ./.;
        fileset = ./flake.nix;
      };
      package = pkgs.prek;
      hooks = {
        alejandra.enable = true;
        deadnix.enable = true;
        statix.enable = true;
      };
    };
    tools = with pkgs; [formula pkg-config clang lld xvfb-run xorg-server mesa sway xdotool imagemagick bun];
    libraries = with pkgs; [raylib jolt sqlite nlohmann_json];
  in {
    packages.${system} = {inherit jolt formula;};
    checks.${system} = {
      inherit jolt;
      pre-commit = preCommit;
    };
    formatter.${system} = pkgs.alejandra;
    devShells.${system}.default = pkgs.mkShell {
      packages = tools ++ preCommit.enabledPackages;
      buildInputs = libraries;
      TRAME = trame;
      JOLT = jolt;
      OFFICE_FONTS = "${pkgs.dejavu_fonts}/share/fonts/truetype";
      LIBGL_DRIVERS_PATH = "${pkgs.mesa}/lib/dri";
      inherit (preCommit) shellHook;
    };
  };
}
