cmake_minimum_required(VERSION 3.22)
project(TopluyoMobileNative LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(NOPEN_BUILD_CLI OFF CACHE BOOL "" FORCE)

get_filename_component(native_deps "${CMAKE_CURRENT_SOURCE_DIR}/../../../../.native-deps" ABSOLUTE)
set(nopenscript_rt "${native_deps}/nopenscript/Runtime")
set(nopenos_root "${native_deps}/nopenos")
set(engine_root "${native_deps}/engine")
set(freetype_root "${native_deps}/freetype")

add_subdirectory("${nopenscript_rt}" nopen_runtime_build)

set(api1 "${nopenos_root}/api/v1")
set(api2 "${nopenos_root}/api/v2")
set(api35 "${nopenos_root}/api/v35")
file(GLOB api_sources CONFIGURE_DEPENDS "${api1}/src/*.c" "${api2}/src/*.c")
set(api35_sources
    "${api35}/src/net_core.c"
    "${api35}/src/net_posix.c"
    "${api35}/src/http.c"
    "${api35}/src/ws.c"
    "${api35}/sdk/native.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/tls_android_jni.c"
)

target_sources(nopen_runtime PRIVATE ${api_sources} ${api35_sources}
    "${api1}/host/posix.c" "${api1}/sdk/native.c"
    "${api2}/host/system.c" "${api2}/sdk/native.c")
target_include_directories(nopen_runtime
    PUBLIC "${api1}/include" "${api2}/include" "${api35}/include"
    PRIVATE "${api1}/src" "${api2}/src" "${api35}/src"
            "${nopenos_root}/include"
            "${native_deps}/sdk")
target_compile_definitions(nopen_runtime PRIVATE _GNU_SOURCE)

set(FT_DISABLE_ZLIB ON CACHE BOOL "" FORCE)
set(FT_DISABLE_BZIP2 ON CACHE BOOL "" FORCE)
set(FT_DISABLE_PNG ON CACHE BOOL "" FORCE)
set(FT_DISABLE_HARFBUZZ ON CACHE BOOL "" FORCE)
set(FT_DISABLE_BROTLI ON CACHE BOOL "" FORCE)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
add_subdirectory("${freetype_root}" freetype_build)
add_subdirectory("${engine_root}/android" nopenui_build)

add_library(topluyo_jni SHARED
    topluyo_jni.c
    topluyo_cards.c
    android_script_host.c
    "${native_deps}/android-host/android_host_manifest.h"
)
target_compile_options(topluyo_jni PRIVATE -Wall -Wextra -Werror)
target_include_directories(topluyo_jni PRIVATE
    "${engine_root}/ui/src"
    "${nopenscript_rt}/include"
    "${nopenscript_rt}/src"
    "${api1}/include"
    "${api2}/include"
    "${api35}/include"
    "${native_deps}/android-host"
)
target_link_libraries(topluyo_jni PRIVATE nopenui_android nopen_runtime ${CMAKE_DL_LIBS})
target_link_options(nopen_runtime PRIVATE "-Wl,-z,max-page-size=16384")
target_link_options(topluyo_jni PRIVATE "-Wl,-z,max-page-size=16384")
