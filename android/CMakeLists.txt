cmake_minimum_required(VERSION 3.22)
include(../native/version.cmake)
project(Superadmin VERSION ${SA_VERSION} LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_C_VISIBILITY_PRESET hidden)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)
set(BUILD_SHARED_LIBS OFF)
add_compile_options(-ffunction-sections -fdata-sections)

foreach(flag IN ITEMS
    INTERPROCEDURAL_OPTIMIZATION OVERRIDE_CXX_FLAGS ENABLE_OBJECT_STREAM ENABLE_ALL_WARNINGS
    DEBUG_RENDERER_IN_DEBUG_AND_RELEASE PROFILER_IN_DEBUG_AND_RELEASE GENERATE_DEBUG_SYMBOLS
    JPH_USE_CPU_COMPUTE JPH_USE_VK JPH_USE_MTL JPH_USE_DX12
    USE_SSE4_1 USE_SSE4_2 USE_AVX USE_AVX2 USE_LZCNT USE_TZCNT USE_F16C USE_FMADD)
    set(${flag} OFF CACHE BOOL "" FORCE)
endforeach()
add_subdirectory("$ENV{OFFICE_JOLT}/Build" jolt EXCLUDE_FROM_ALL)

foreach(tool IN ITEMS ANIM_UTILS CWEBP DWEBP GIF2WEBP IMG2WEBP VWEBP WEBPINFO LIBWEBPMUX WEBPMUX EXTRAS)
    set(WEBP_BUILD_${tool} OFF CACHE BOOL "" FORCE)
endforeach()
add_subdirectory("$ENV{OFFICE_WEBP}" webp EXCLUDE_FROM_ALL)
add_library(sqlite STATIC "$ENV{OFFICE_SQLITE}/sqlite3.c")
target_compile_definitions(sqlite PRIVATE SQLITE_OMIT_LOAD_EXTENSION SQLITE_DQS=0)
target_include_directories(sqlite PUBLIC "$ENV{OFFICE_SQLITE}")

set(ray "$ENV{OFFICE_RAYLIB}/src")
set(glue "${CMAKE_ANDROID_NDK}/sources/android/native_app_glue")
add_library(raylib STATIC
    "${ray}/rcore.c" "${ray}/rtext.c" "${ray}/rmodels.c" "${ray}/rtextures.c"
    "${ray}/rshapes.c" "${ray}/raudio.c")
target_compile_definitions(raylib PUBLIC PLATFORM_ANDROID GRAPHICS_API_OPENGL_ES3 SUPPORT_FILEFORMAT_JPG=1)
target_include_directories(raylib PUBLIC "${ray}" "${glue}")

file(GLOB office CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../native/*.cpp")
add_library(superadmin SHARED ${office} main_android.cpp "${glue}/android_native_app_glue.c")
set_source_files_properties("${glue}/android_native_app_glue.c" PROPERTIES COMPILE_OPTIONS -fvisibility=default)
target_include_directories(superadmin PRIVATE ../native "$ENV{OFFICE_JSON}/include" "$ENV{OFFICE_WEBP}/src")
target_compile_definitions(superadmin PRIVATE SA_ASSET_DIRECTORY="office" SA_FONT_DIRECTORY="fonts" SA_VERSION="${SA_VERSION}")
target_link_options(superadmin PRIVATE -Wl,--wrap=fopen -Wl,--gc-sections -Wl,-z,max-page-size=16384
    "$<$<CONFIG:Release>:-Wl,--strip-all>")
target_link_libraries(superadmin PRIVATE raylib Jolt sqlite webpdecoder android log EGL GLESv3 OpenSLES dl m)
