cmake_minimum_required(VERSION 3.22)
include(../native/version.cmake)
project(Superadmin VERSION ${SA_VERSION} LANGUAGES C CXX)

if(NOT EMSCRIPTEN)
    message(FATAL_ERROR "Configure the browser build with emcmake")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-pthread -fwasm-exceptions)
add_link_options(-pthread -fwasm-exceptions)
set(WEBP_ENABLE_SIMD OFF CACHE BOOL "" FORCE)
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
add_library(raylib STATIC
    "${ray}/rcore.c" "${ray}/rtext.c" "${ray}/rmodels.c" "${ray}/rtextures.c"
    "${ray}/rshapes.c" "${ray}/raudio.c")
set_property(SOURCE "${ray}/rcore.c" APPEND PROPERTY COMPILE_OPTIONS
    -include "${CMAKE_CURRENT_SOURCE_DIR}/raylib_web.h")
target_compile_definitions(raylib PUBLIC PLATFORM_WEB GRAPHICS_API_OPENGL_ES3 SUPPORT_FILEFORMAT_JPG=1)
target_include_directories(raylib PUBLIC "${ray}")

file(GLOB office CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../native/*.cpp")
list(FILTER office EXCLUDE REGEX "/bridge\\.cpp$")
add_executable(superadmin ${office} main_web.cpp)
target_include_directories(superadmin PRIVATE ../native "$ENV{OFFICE_JSON}/include" "$ENV{OFFICE_WEBP}/src")
target_compile_definitions(superadmin PRIVATE SA_ASSET_DIRECTORY="office" SA_FONT_DIRECTORY="fonts" SA_VERSION="${SA_VERSION}")
target_link_libraries(superadmin PRIVATE raylib Jolt sqlite webpdecoder)
target_link_options(superadmin PRIVATE
    -sENVIRONMENT=web,worker -sINVOKE_RUN=0 -sDYNAMIC_EXECUTION=0
    -sUSE_GLFW=3 -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2
    -sPTHREAD_POOL_SIZE=5 -sINITIAL_MEMORY=512MB -sALLOW_MEMORY_GROWTH=1
    -sSTACK_SIZE=4MB -sDEFAULT_PTHREAD_STACK_SIZE=4MB
    -sEXPORTED_FUNCTIONS=_main,_malloc,_free,_sa_web_start,_sa_web_frame,_sa_web_touch,_sa_web_mouse,_sa_web_cancel,_sa_web_edit,_sa_web_resize
    -sEXPORTED_RUNTIME_METHODS=UTF8ToString,HEAPU8,HEAPF32
    "SHELL:--preload-file '$ENV{OFFICE_ASSETS}@/office'")

file(GLOB artwork CONFIGURE_DEPENDS "$ENV{OFFICE_ASSETS}/*")
set_property(TARGET superadmin APPEND PROPERTY LINK_DEPENDS "${artwork}")
foreach(font IN ITEMS DejaVuSans.ttf DejaVuSansCondensed-Bold.ttf DejaVuSansMono.ttf)
    set_property(TARGET superadmin APPEND PROPERTY LINK_DEPENDS "$ENV{OFFICE_FONTS}/${font}")
    target_link_options(superadmin PRIVATE "SHELL:--preload-file '$ENV{OFFICE_FONTS}/${font}@/fonts/${font}'")
endforeach()

# Ninja must relink if either companion file disappears.
add_custom_command(TARGET superadmin POST_BUILD
    BYPRODUCTS superadmin.wasm superadmin.data
    COMMAND "${CMAKE_COMMAND}" -E true)

file(GLOB modules CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.mjs")
list(FILTER modules EXCLUDE REGEX "/(main|connection|tests?|.*[.-]test)\\.mjs$")
foreach(image IN ITEMS panorama.jpg actions.png neon.png superadmin.png)
    file(REAL_PATH "$ENV{OFFICE_ASSETS}/${image}" source)
    install(FILES "${source}" DESTINATION . RENAME "${image}" COMPONENT browser)
endforeach()
configure_file(index.html index.html @ONLY)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/index.html" office.css main.mjs connection.mjs ${modules}
    "${CMAKE_CURRENT_BINARY_DIR}/superadmin.js"
    "${CMAKE_CURRENT_BINARY_DIR}/superadmin.wasm"
    "${CMAKE_CURRENT_BINARY_DIR}/superadmin.data"
    DESTINATION . COMPONENT browser)
