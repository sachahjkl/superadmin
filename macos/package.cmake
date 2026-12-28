include(FetchContent)
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()
FetchContent_Declare(sa_sparkle
    URL "https://github.com/sparkle-project/Sparkle/releases/download/2.11.1/Sparkle-2.11.1.tar.xz"
    URL_HASH SHA256=d1ab0b72bb04127d1bc3c530a65521a69399149c772d18937e4b5a18a73ade98)
FetchContent_MakeAvailable(sa_sparkle)
set(sparkle_framework "${sa_sparkle_SOURCE_DIR}/Sparkle.framework")

set(icon "${CMAKE_CURRENT_BINARY_DIR}/Superadmin.icns")
set(iconset "${CMAKE_CURRENT_BINARY_DIR}/Superadmin.iconset")
set(icon_png "${SA_INPUTS}/Superadmin.png")
set(icon_commands)
foreach(size IN ITEMS 16 32 128 256 512)
    math(EXPR retina_size "${size} * 2")
    list(APPEND icon_commands
        COMMAND /usr/bin/sips -z ${size} ${size} "${icon_png}"
            --out "${iconset}/icon_${size}x${size}.png"
        COMMAND /usr/bin/sips -z ${retina_size} ${retina_size} "${icon_png}"
            --out "${iconset}/icon_${size}x${size}@2x.png")
endforeach()
add_custom_command(OUTPUT "${icon}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${iconset}"
    ${icon_commands}
    COMMAND /usr/bin/iconutil --convert icns --output "${icon}" "${iconset}"
    DEPENDS "${icon_png}"
    VERBATIM)

set(worker "${SA_INPUTS}/worker.js")
set_source_files_properties("${icon}" "${worker}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
target_sources(superadmin PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/connection_macos.mm"
    "${CMAKE_CURRENT_LIST_DIR}/dictation_macos.mm"
    "${CMAKE_CURRENT_LIST_DIR}/main_macos.mm"
    "${icon}" "${worker}")
target_compile_options(superadmin PRIVATE "$<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>")
target_link_options(superadmin PRIVATE "LINKER:-rpath,@executable_path/../Frameworks")
target_link_libraries(superadmin PRIVATE "${sparkle_framework}"
    "-framework AppKit"
    "-framework AVFoundation"
    "-framework Speech"
    "-framework Cocoa"
    "-framework IOKit"
    "-framework JavaScriptCore"
    "-framework Security")
set_target_properties(superadmin PROPERTIES
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_LIST_DIR}/Info.plist.in"
    OUTPUT_NAME Superadmin
    OBJCXX_STANDARD 20
    OBJCXX_STANDARD_REQUIRED TRUE
    SKIP_BUILD_RPATH TRUE)

set(app "$<TARGET_BUNDLE_DIR:superadmin>")
set(frameworks "$<TARGET_BUNDLE_CONTENT_DIR:superadmin>/Frameworks")
set(embedded_sparkle "${frameworks}/Sparkle.framework")
add_custom_command(TARGET superadmin POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${frameworks}"
    COMMAND "${CMAKE_COMMAND}" -E rm -rf "${embedded_sparkle}"
    # Keep the versioned framework's symlinks and code signatures intact.
    COMMAND /usr/bin/ditto "${sparkle_framework}" "${embedded_sparkle}"
    VERBATIM)

set(sparkle_version_dir "${embedded_sparkle}/Versions/B")
set(autoupdate "${sparkle_version_dir}/Autoupdate")
set(updater "${sparkle_version_dir}/Updater.app")
set(installer "${sparkle_version_dir}/XPCServices/Installer.xpc")
set(downloader "${sparkle_version_dir}/XPCServices/Downloader.xpc")
set(archive "${CMAKE_BINARY_DIR}/Superadmin-macos-arm64.zip")
add_custom_target(macos-archive
    # Sign inside out so each outer signature seals the current nested signatures.
    COMMAND /usr/bin/codesign --force --sign - --options runtime
        "${autoupdate}" "${updater}" "${installer}"
    COMMAND /usr/bin/codesign --force --sign - --options runtime --preserve-metadata=entitlements
        "${downloader}"
    COMMAND /usr/bin/codesign --force --sign - --options runtime "${embedded_sparkle}"
    COMMAND /usr/bin/codesign --force --sign - "${app}"
    COMMAND /usr/bin/codesign --verify --strict "${autoupdate}" "${updater}" "${installer}" "${downloader}"
    COMMAND /usr/bin/codesign --verify --deep --strict --verbose=2 "${app}"
    COMMAND /usr/bin/plutil -lint "$<TARGET_BUNDLE_CONTENT_DIR:superadmin>/Info.plist"
    COMMAND /usr/bin/lipo "$<TARGET_FILE:superadmin>" -verify_arch arm64
    COMMAND "$<TARGET_FILE:superadmin>" --version
    COMMAND /usr/bin/ditto -c -k --sequesterRsrc --keepParent "${app}" "${archive}.tmp"
    COMMAND /usr/bin/tar -tf "${archive}.tmp" "Superadmin.app/Contents/MacOS/Superadmin"
    COMMAND "${CMAKE_COMMAND}" -E rename "${archive}.tmp" "${archive}"
    DEPENDS superadmin
    BYPRODUCTS "${archive}"
    VERBATIM)
