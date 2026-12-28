{
  pkgs,
  formula,
  trame,
  jolt-source,
  artwork,
  sqlite,
  version,
  src,
}: let
  inputs = pkgs.stdenvNoCC.mkDerivation {
    pname = "superadmin-desktop-inputs";
    inherit version src;
    TRAME = trame;
    nativeBuildInputs = [formula pkgs.bun pkgs.librsvg];
    dontConfigure = true;
    dontFixup = true;
    postPatch = ''patchShebangs build.sh'';
    buildPhase = ''
      export HOME="$TMPDIR"
      ./build.sh desktop-inputs "$out"
    '';
    installPhase = ''
      mkdir -p "$out"/{office,fonts,jolt,raylib,json}
      install -Dm755 build/admintool "$out/bin/admintool"
      cp -L ${artwork}/* "$out/office/"
      test -s "$out/office/founder.jpg"
      cp -L ${pkgs.dejavu_fonts}/share/fonts/truetype/{DejaVuSans,DejaVuSansMono,DejaVuSansCondensed-Bold}.ttf "$out/fonts/"
      cp -r ${jolt-source}/{Build,Jolt,LICENSE} "$out/jolt/"
      cp -r ${pkgs.raylib.src}/{src,cmake,CMakeLists.txt,CMakeOptions.txt,raylib.pc.in,LICENSE,README.md} "$out/raylib/"
      cp -r ${pkgs.nlohmann_json.src}/{include,LICENSE.MIT} "$out/json/"
      cp -r ${pkgs.libwebp.src} "$out/webp"
      cp -r ${sqlite} "$out/sqlite"
    '';
  };
  sodium = pkgs.libsodium.overrideAttrs (_: {dontDisableStatic = true;});
  tools = with pkgs; [cmake ninja pkg-config wayland-scanner];
  libraries = with pkgs; [
    sodium
    wayland
    wayland-protocols
    libxkbcommon
    libGL
    libx11
    libxrandr
    libxinerama
    libxcursor
    libxi
    libxext
    xorgproto
  ];
in {
  inherit inputs;
  shell = pkgs.mkShell {
    packages = [formula pkgs.clang pkgs.lld pkgs.ccache] ++ tools;
    buildInputs = libraries;
    TRAME = trame;
    SA_INPUTS = inputs;
  };
  check = pkgs.stdenv.mkDerivation {
    pname = "superadmin-desktop-check";
    inherit version src;
    nativeBuildInputs = tools;
    buildInputs = libraries;
    configurePhase = ''
      cmake -S desktop -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug \
        -DCMAKE_C_FLAGS_DEBUG=-O0 -DCMAKE_CXX_FLAGS_DEBUG=-O0 \
        -DSA_INPUTS=${inputs} -DSA_BUILD=4
    '';
    buildPhase = ''cmake --build build --parallel "$NIX_BUILD_CORES"'';
    doCheck = true;
    checkPhase = ''ctest --test-dir build --output-on-failure'';
    installPhase = ''touch "$out"'';
  };
}
