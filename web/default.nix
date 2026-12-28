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
  tools = [formula] ++ (with pkgs; [emscripten binaryen cmake ninja]);
  environment = {
    TRAME = trame;
    EM_CONFIG = "${pkgs.emscripten}/share/emscripten/.emscripten";
    EMCC_CORES = "3";
    BINARYEN_CORES = "3";
    OFFICE_FONTS = "${pkgs.dejavu_fonts}/share/fonts/truetype";
    OFFICE_ASSETS = artwork;
    OFFICE_RAYLIB = pkgs.raylib.src;
    OFFICE_SQLITE = sqlite;
    OFFICE_WEBP = pkgs.libwebp.src;
    OFFICE_JSON = pkgs.nlohmann_json.src;
    OFFICE_JOLT = jolt-source;
  };
in {
  shell = pkgs.mkShellNoCC (environment // {packages = tools;});
  package = pkgs.stdenvNoCC.mkDerivation (environment
    // {
      pname = "superadmin-web";
      inherit version src;
      nativeBuildInputs = tools;
      dontConfigure = true;
      dontFixup = true;
      postPatch = ''patchShebangs build.sh'';
      buildPhase = ''
        export HOME="$TMPDIR"
        ./build.sh web release
      '';
      installPhase = ''
        mkdir -p "$out"
        cp -r build/web/. "$out/"
      '';
    });
}
