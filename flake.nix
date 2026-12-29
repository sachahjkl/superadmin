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
        fileset = lib.fileset.unions [./flake.nix ./android/default.nix ./web/default.nix ./desktop/default.nix ./.github/workflows];
      };
      package = pkgs.prek;
      hooks = {
        actionlint.enable = true;
        alejandra.enable = true;
        deadnix.enable = true;
        statix.enable = true;
      };
    };
    ftlc = let
      version = "0.4.28";
      exe = pkgs.fetchurl {
        url = "https://github.com/rysana-os/ftlc/releases/download/${version}/ftlc-x64-linux";
        hash = "sha256-qnRaXBme1lbBCeTcQfttJRFooqiynLxOqwquOCJxZlw=";
      };
    in
      pkgs.runCommand "ftlc-${version}" {} ''
        install -Dm755 ${exe} "$out/bin/ftlc"
      '';
    atlases = pkgs.stdenv.mkDerivation {
      name = "superadmin-atlases";
      src = lib.fileset.toSource {
        root = ./.;
        fileset = lib.fileset.unions (toolFiles
          ++ [
            ./tools
            ./assets/froment.svg
            ./assets/icon-192.png
            ./native/bridge.h
            ./native/office.hpp
            ./native/scene.hpp
            ./native/cart.hpp
            ./native/icons.hpp
            ./native/hands.hpp
            ./native/mug.hpp
            ./native/equipment.hpp
            ./native/defibrillator.hpp
            ./native/defibrillator.cpp
            ./native/mesh.cpp
            ./native/tools.cpp
            ./native/props.cpp
            ./native/sidearm.cpp
            ./native/magnet.cpp
            ./native/locksmith.cpp
            ./native/stationery.cpp
            ./native/sip.hpp
          ]);
      };
      TRAME = trame;
      nativeBuildInputs = [formula pkgs.clang pkgs.librsvg];
      buildInputs = [pkgs.raylib];
      postPatch = ''patchShebangs build.sh'';
      dontConfigure = true;
      dontBuild = true;
      installPhase = ''
        export HOME="$TMPDIR"
        ./build.sh atlas "$out"
      '';
    };
    artwork =
      pkgs.runCommand "superadmin-art" {
        FONTCONFIG_FILE = pkgs.makeFontsConf {fontDirectories = [pkgs.dejavu_fonts];};
        nativeBuildInputs = [pkgs.librsvg];
      } ''
        export HOME="$TMPDIR"
        mkdir "$out"
        ln -s ${./assets}/*.jpg ${./assets}/executive/founder.jpg "$out/"
        ln -s ${./assets/hands}/*.png "$out/"
        ln -s ${./assets/sound}/*/*.ogg "$out/"
        ln -s ${atlases}/*.png "$out/"
        rsvg-convert --stylesheet ${./assets/neon.css} ${./assets}/froment.svg -o "$out/neon.png"
        rsvg-convert ${./assets}/courtyard.svg -o "$out/courtyard.png"
        rsvg-convert -w 128 -h 128 ${./assets/superadmin.svg} -o "$out/superadmin.png"
        for picture in ${./assets}/notices/*.svg ${./assets}/executive/*.svg; do
          rsvg-convert "$picture" -o "$out/$(basename "$picture" .svg).png"
        done
      '';
    compiler = with pkgs; [formula pkg-config clang lld];
    testing = with pkgs; [ccache ftlc xvfb-run xorg-server mesa];
    tools = compiler ++ testing ++ (with pkgs; [sway wlrctl wtype xdotool imagemagick librsvg bun nodejs]);
    headers = with pkgs; [raylib sqlite nlohmann_json libwebp];
    libraries = headers ++ [jolt];
    environment = {
      TRAME = trame;
      JOLT = jolt;
      OFFICE_FONTS = "${pkgs.dejavu_fonts}/share/fonts/truetype";
      OFFICE_ASSETS = artwork;
      FTLC_INCLUDES = lib.concatMapStringsSep " " (dep: "-I${lib.getDev dep}/include") headers;
      LIBGL_DRIVERS_PATH = "${pkgs.mesa}/lib/dri";
    };
    version = lib.removeSuffix "\n" (builtins.readFile ./VERSION);
    toolFiles = [./build.sh ./tools/admintool ./minisign2.pub ./VERSION];
    source = lib.fileset.toSource {
      root = ./.;
      fileset = lib.fileset.unions (toolFiles
        ++ [
          ./CHANGELOG.md
          ./changelog.d
          ./desktop
          ./native
          ./README.md
          ./ROADMAP.md
          ./src
          ./tests
          ./tools
        ]);
    };
    sqliteSource = pkgs.fetchzip {
      url = "https://www.sqlite.org/2026/sqlite-amalgamation-3540100.zip";
      hash = "sha256-NFLUmOWa5iXvBsM98QW3nw/PulG9H3iI6V9vMnpcBK4=";
    };
    desktop = import ./desktop {
      inherit pkgs formula trame jolt-source artwork version;
      sqlite = sqliteSource;
      src = lib.fileset.toSource {
        root = ./.;
        fileset = lib.fileset.unions (toolFiles
          ++ [
            ./assets/superadmin.svg
            ./desktop
            ./macos
            ./native
            ./src
            ./web
          ]);
      };
    };
    web = import ./web {
      inherit pkgs formula trame jolt-source artwork version;
      sqlite = sqliteSource;
      src = lib.fileset.toSource {
        root = ./.;
        fileset = lib.fileset.unions (toolFiles ++ [./web ./native]);
      };
    };
    android = import ./android {
      inherit nixpkgs system pkgs formula trame jolt-source artwork version toolFiles;
      sqlite = sqliteSource;
      src = lib.fileset.toSource {
        root = ./.;
        fileset = lib.fileset.unions (toolFiles ++ [./android ./native]);
      };
    };
    native =
      environment
      // {
        inherit version;
        src = source;
        buildInputs = libraries;
        dontConfigure = true;
        postPatch = ''patchShebangs build.sh'';
        preBuild = ''
          export HOME="$TMPDIR"
        '';
      };
    whisperModel = pkgs.fetchurl {
      name = "ggml-tiny.bin";
      url = "https://huggingface.co/ggerganov/whisper.cpp/resolve/5359861c739e955e79d9a303bcbc70fb988958b1/ggml-tiny.bin";
      hash = "sha256-vgfgSOHlma1GNByNKhNWRQl6U4IhZ4t6zdGxkZxuGyE=";
    };
    desktopItem = pkgs.makeDesktopItem {
      name = "superadmin";
      desktopName = "Superadmin";
      comment = "Run OpenCode sessions from a first-person office";
      exec = "superadmin";
      icon = "superadmin";
      categories = ["Development"];
    };
    speechPath = lib.makeBinPath [pkgs.pipewire pkgs.whisper-cpp];
    # The CI executable uses nix-ld. Keep its libraries private to the game.
    launcher = pkgs.stdenvNoCC.mkDerivation {
      pname = "superadmin-launcher";
      inherit version;
      dontUnpack = true;
      dontBuild = true;
      nativeBuildInputs = [pkgs.copyDesktopItems pkgs.makeWrapper];
      desktopItems = [desktopItem];
      runtime = lib.makeLibraryPath (with pkgs; [
        libx11
        libxrandr
        libxinerama
        libxcursor
        libxi
        libxext
        libglvnd
        wayland
        libxkbcommon
        libdecor
        alsa-lib
        libpulseaudio
        mesa
      ]);
      installPhase = ''
        runHook preInstall
        makeWrapper ${pkgs.coreutils}/bin/env "$out/bin/superadmin" \
          --add-flags '"$HOME/.local/bin/superadmin-linux-x86_64"' \
          --suffix NIX_LD_LIBRARY_PATH : "$runtime" \
          --prefix PATH : ${lib.makeBinPath [pkgs.curl]}:${speechPath} \
          --set-default SUPERADMIN_WHISPER_MODEL ${whisperModel}
        install -Dm644 ${./assets/superadmin.svg} "$out/share/icons/hicolor/scalable/apps/superadmin.svg"
        runHook postInstall
      '';
      doInstallCheck = true;
      installCheckPhase = ''
        export HOME="$TMPDIR/test home"
        mkdir -p "$HOME/.local/bin"
        ln -s ${pkgs.bash}/bin/bash "$HOME/.local/bin/superadmin-linux-x86_64"
        "$out/bin/superadmin" -ec '
          test "$1" = "--server=Test office"
          test -s "$SUPERADMIN_WHISPER_MODEL"
          test -n "$NIX_LD_LIBRARY_PATH"
          command -v pw-record whisper-cli curl
        ' launcher "--server=Test office"
      '';
      meta.mainProgram = "superadmin";
    };
    superadmin = pkgs.stdenv.mkDerivation (native
      // {
        pname = "superadmin";
        nativeBuildInputs = compiler ++ [pkgs.copyDesktopItems pkgs.makeWrapper];
        buildPhase = ''
          runHook preBuild
          ./build.sh build release
          runHook postBuild
        '';
        desktopItems = [desktopItem];
        installPhase = ''
          runHook preInstall
          install -Dm755 build/superadmin "$out/bin/superadmin"
          wrapProgram "$out/bin/superadmin" \
            --prefix PATH : ${speechPath} \
            --set SUPERADMIN_WHISPER_MODEL ${whisperModel}
          install -Dm644 ${./assets/superadmin.svg} "$out/share/icons/hicolor/scalable/apps/superadmin.svg"
          install -Dm644 README.md "$out/share/doc/superadmin/README.md"
          install -Dm644 ${./assets/README.md} "$out/share/doc/superadmin/artwork.md"
          for group in ${./assets/sound}/*; do
            install -Dm644 "$group/SOURCES.md" "$out/share/doc/superadmin/sound/$(basename "$group")/SOURCES.md"
          done
          runHook postInstall
        '';
        doInstallCheck = true;
        installCheckPhase = ''
          "$out/bin/superadmin" --version
          "$out/bin/superadmin" --help
        '';
        meta = {
          description = "Run OpenCode sessions from a first-person office";
          mainProgram = "superadmin";
          platforms = [system];
        };
      });
    officeCheck = pkgs.stdenv.mkDerivation (native
      // {
        pname = "superadmin-check";
        nativeBuildInputs = compiler ++ testing;
        CCACHE_DISABLE = "1";
        buildPhase = ''
          runHook preBuild
          ./build.sh check
          runHook postBuild
        '';
        installPhase = ''touch "$out"'';
      });
    plugin = pkgs.buildNpmPackage {
      pname = "superadmin-opencode-plugin";
      inherit version;
      src = lib.fileset.toSource {
        root = ./plugin;
        fileset = lib.fileset.unions [
          ./plugin/package.json
          ./plugin/package-lock.json
          ./plugin/tsconfig.json
          ./plugin/index.ts
          ./plugin/rooms.ts
          ./plugin/rpc.ts
          ./plugin/rooms.test.ts
          ./plugin/test-support
          ./plugin/http.test.ts
        ];
      };
      npmDepsHash = "sha256-MhY0ijk2u5x/IyURyu0UHtcBVnAUTxobIGvsdVGMwHA=";
      nativeBuildInputs = [pkgs.bun];
      npmBuildScript = "check";
      doCheck = true;
      checkPhase = ''bun test ./rooms.test.ts'';
      installPhase = ''
        install -Dm644 -t "$out" index.ts rpc.ts rooms.ts package.json
      '';
    };
  in {
    packages.${system} = {
      inherit jolt formula ftlc superadmin launcher plugin artwork;
      desktop-inputs = desktop.inputs;
      inherit (android) apk publisher;
      web = web.package;
      default = superadmin;
    };
    checks.${system} = {
      inherit jolt superadmin launcher plugin;
      inherit (android) apk publisher;
      web = web.package;
      web-tests = pkgs.runCommand "superadmin-web-tests" {nativeBuildInputs = [pkgs.bun];} ''
        cd ${./web}
        bun test ./tests
        touch "$out"
      '';
      office = officeCheck;
      desktop = desktop.check;
      pre-commit = preCommit;
    };
    formatter.${system} = pkgs.alejandra;
    devShells.${system} = {
      android = android.shell;
      desktop = desktop.shell;
      web = web.shell;
      default = pkgs.mkShell (environment
        // {
          LD_LIBRARY_PATH = lib.makeLibraryPath [pkgs.wayland];
          packages = tools ++ preCommit.enabledPackages;
          buildInputs = libraries;
          inherit (preCommit) shellHook;
        });
    };
  };
}
