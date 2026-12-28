{
  nixpkgs,
  system,
  pkgs,
  formula,
  trame,
  jolt-source,
  artwork,
  sqlite,
  version,
  src,
}: let
  # Keep the Android SDK licence and the cross compiler out of the desktop shell.
  android = import nixpkgs {
    inherit system;
    config = {
      android_sdk.accept_license = true;
      allowUnfree = true;
    };
  };
  ndkVersion = "29.0.14206865";
  sdk = options: let
    result = android.androidenv.composeAndroidPackages ({
        platformVersions = ["34"];
        buildToolsVersions = ["37.0.0"];
        includeCmake = false;
      }
      // options);
  in "${result.androidsdk}/libexec/android-sdk";
  home = sdk {
    includeNDK = true;
    inherit ndkVersion;
  };
  emulator = sdk {
    includeEmulator = true;
    includeSystemImages = true;
    systemImageTypes = ["default"];
    abiVersions = ["x86_64"];
  };
  androidJson = pkgs.fetchurl {
    url = "https://repo.maven.apache.org/maven2/com/vaadin/external/google/android-json/0.0.20131108.vaadin1/android-json-0.0.20131108.vaadin1.jar";
    hash = "sha256-37e64vQEz+C3K00jlEaYy3FrdmUXGBKgpND1kmwPrHk=";
  };
  # Raylib requests ES2 and skips translated function keys when it records the previous frame.
  raylib = pkgs.applyPatches {
    name = "raylib-android-es3";
    src = pkgs.raylib.src;
    postPatch = ''
      substituteInPlace src/platforms/rcore_android.c \
        --replace-fail 'EGL_CONTEXT_CLIENT_VERSION, 2,' 'EGL_CONTEXT_CLIENT_VERSION, 3,' \
        --replace-fail 'i < 260; i++' 'i < MAX_KEYBOARD_KEYS; i++' \
        --replace-fail 'CORE.Input.Keyboard.keyPressedQueue[CORE.Input.Keyboard.keyPressedQueueCount] = key;' \
          'if (CORE.Input.Keyboard.keyPressedQueueCount < MAX_KEY_PRESSED_QUEUE) CORE.Input.Keyboard.keyPressedQueue[CORE.Input.Keyboard.keyPressedQueueCount++] = key;' \
        --replace-fail 'CORE.Input.Keyboard.keyPressedQueueCount++;' ""
    '';
  };
  tools = [formula] ++ (with pkgs; [jdk21_headless ninja cmake zip unzip ccache]);
  environment = {
    TRAME = trame;
    ANDROID_HOME = home;
    ANDROID_JSON_JAR = androidJson;
    ANDROID_NDK_ROOT = "${home}/ndk/${ndkVersion}";
    OFFICE_FONTS = "${pkgs.dejavu_fonts}/share/fonts/truetype";
    OFFICE_ASSETS = artwork;
    OFFICE_RAYLIB = raylib;
    OFFICE_SQLITE = sqlite;
    OFFICE_WEBP = pkgs.libwebp.src;
    OFFICE_JSON = pkgs.nlohmann_json.src;
    OFFICE_JOLT = jolt-source;
  };
in {
  shell = pkgs.mkShellNoCC (environment
    // {
      packages = tools;
      ANDROID_EMULATOR_SDK = emulator;
      shellHook = ''
        export PATH="${home}/platform-tools:${home}/build-tools/37.0.0:${emulator}/emulator:$PATH"
      '';
    });
  publisher = pkgs.stdenvNoCC.mkDerivation {
    pname = "superadmin-publisher";
    inherit version;
    src = pkgs.lib.fileset.toSource {
      root = ../.;
      fileset = pkgs.lib.fileset.unions [../build.sh ../tools/admintool];
    };
    TRAME = trame;
    nativeBuildInputs = [formula pkgs.makeWrapper];
    dontConfigure = true;
    postPatch = ''patchShebangs build.sh'';
    buildPhase = ''
      export HOME="$TMPDIR"
      ./build.sh --help
    '';
    installPhase = ''
      install -Dm755 build/admintool "$out/bin/admintool"
      wrapProgram "$out/bin/admintool" \
        --prefix PATH : "${pkgs.lib.makeBinPath [pkgs.coreutils pkgs.openssl pkgs.jdk21_headless pkgs.unzip]}:${sdk {}}/build-tools/37.0.0"
    '';
  };
  apk = pkgs.stdenvNoCC.mkDerivation (environment
    // {
      pname = "superadmin-android";
      inherit version src;
      nativeBuildInputs = tools;
      dontConfigure = true;
      dontFixup = true;
      postPatch = ''patchShebangs build.sh'';
      buildPhase = ''
        export HOME="$TMPDIR"
        ./build.sh android-test
        ./build/admintool android all release unsigned
      '';
      installPhase = ''
        install -Dm644 build/superadmin-unsigned.apk "$out/superadmin-unsigned.apk"
      '';
    });
}
