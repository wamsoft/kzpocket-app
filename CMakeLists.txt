cmake_minimum_required(VERSION 3.24)

# kzpocket-app — PocketJS (kzpocket) の UI で作るアプリのための SDL3 のホスト
#
# 依存のソース (glyphware / kzpocket / PocketJS) は「ローカルの checkout があればそれ、無ければ GitHub」。
# 場所は GLYPHWARE_DIR / KZPOCKET_DIR / POCKETJS_DIR (既定はこのリポジトリの隣)。版は cmake/pins.cmake。
# SDL3 と nlohmann_json は find_package で探す (vcpkg でも、Debian の -dev パッケージでもよい)。
#
# 使う側 (アプリ) は add_subdirectory でこのリポジトリを取り込み、kzpocket_app につなぐ。

add_compile_options("$<$<AND:$<C_COMPILER_ID:MSVC>,$<COMPILE_LANGUAGE:C>>:/utf-8>")
add_compile_options("$<$<AND:$<CXX_COMPILER_ID:MSVC>,$<COMPILE_LANGUAGE:CXX>>:/utf-8>")

if(NOT CMAKE_TOOLCHAIN_FILE AND DEFINED ENV{VCPKG_ROOT} AND EXISTS "$ENV{VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake")
    set(CMAKE_TOOLCHAIN_FILE "$ENV{VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake" CACHE FILEPATH "vcpkg toolchain")
endif()

project(kzpocket_app VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)
include(${CMAKE_CURRENT_LIST_DIR}/cmake/pins.cmake)

get_filename_component(_kzapp_parent "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(GLYPHWARE_DIR "${_kzapp_parent}/glyphware" CACHE PATH "glyphware source (fetched from GitHub if missing)")
set(KZPOCKET_DIR "${_kzapp_parent}/kzpocket" CACHE PATH "kzpocket source (fetched from GitHub if missing)")
set(POCKETJS_DIR "${_kzapp_parent}/pocketjs" CACHE PATH "PocketJS source (fetched from GitHub if missing)")
set(KZAPP_POCKET_SDK_DIR "" CACHE PATH "Prebuilt PocketJS C SDK directory (empty: build it from POCKETJS_DIR)")
foreach(_dep GLYPHWARE KZPOCKET POCKETJS)
    set(KZAPP_${_dep}_REV "${KZAPP_PIN_${_dep}}")
endforeach()
option(KZAPP_BUILD_EXAMPLES "Build the examples" ${PROJECT_IS_TOP_LEVEL})

# コミットの hash は浅い clone で取れないので、そのときは全部取る
function(kzapp_shallow tag out)
    if(tag MATCHES "^[0-9a-f]+$")
        set(${out} FALSE PARENT_SCOPE)
    else()
        set(${out} TRUE PARENT_SCOPE)
    endif()
endfunction()

# 隣の checkout の HEAD が固定の版と違えば警告する
function(kzapp_check_pin name dir tag)
    find_package(Git QUIET)
    if(NOT GIT_FOUND OR NOT tag MATCHES "^[0-9a-f]+$")
        return()
    endif()
    execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${dir}" rev-parse HEAD
        OUTPUT_VARIABLE head OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET RESULT_VARIABLE r)
    if(r EQUAL 0 AND NOT head STREQUAL tag)
        message(WARNING "kzpocket-app: ${name} の checkout (${dir}) は ${head} で、固定の版 ${tag} (cmake/pins.cmake) と違う")
    endif()
endfunction()

# ローカルの checkout があれば add_subdirectory、無ければ GitHub から FetchContent
function(kzapp_add_source name dir repo tag)
    if(TARGET ${name})
        return()
    endif()
    if(EXISTS "${dir}/CMakeLists.txt")
        message(STATUS "kzpocket-app: ${name} from ${dir}")
        kzapp_check_pin(${name} "${dir}" "${tag}")
        add_subdirectory("${dir}" "${CMAKE_BINARY_DIR}/_local/${name}")
    else()
        message(STATUS "kzpocket-app: ${name} not found at ${dir}, fetching ${repo}@${tag}")
        kzapp_shallow("${tag}" shallow)
        FetchContent_Declare(${name} GIT_REPOSITORY ${repo} GIT_TAG ${tag} GIT_SHALLOW ${shallow})
        FetchContent_MakeAvailable(${name})
    endif()
endfunction()

# 依存は静的ライブラリで作る
set(BUILD_SHARED_LIBS OFF)

if(NOT TARGET glyphware)
    set(GLYPHWARE_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(GLYPHWARE_INSTALL OFF CACHE BOOL "" FORCE)
    kzapp_add_source(glyphware "${GLYPHWARE_DIR}" https://github.com/wamsoft/glyphware.git ${KZAPP_GLYPHWARE_REV})
endif()

if(NOT TARGET kzpocket_glyphware)
    if(EXISTS "${POCKETJS_DIR}/tools/pocket.ts")
        kzapp_check_pin(pocketjs "${POCKETJS_DIR}" "${KZAPP_POCKETJS_REV}")
    endif()
    include(${CMAKE_CURRENT_LIST_DIR}/cmake/pocket_sdk.cmake)
    set(KZPOCKET_SDK_DIR "${KZAPP_POCKET_SDK_RESOLVED}" CACHE PATH "" FORCE)
    kzapp_add_source(kzpocket "${KZPOCKET_DIR}" https://github.com/wamsoft/kzpocket.git ${KZAPP_KZPOCKET_REV})
    if(NOT TARGET kzpocket_glyphware)
        message(FATAL_ERROR "kzpocket_glyphware was not built (glyphware target missing)")
    endif()
endif()

unset(BUILD_SHARED_LIBS)

find_package(SDL3 CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)

#------------------------------------------------------------------------------
# kzpocket_app (ホスト)
#------------------------------------------------------------------------------
add_library(kzpocket_app STATIC
    src/app.cpp
    src/pad.cpp
    src/sdl_mesh2d.cpp)
add_library(kzpocket_app::kzpocket_app ALIAS kzpocket_app)
target_include_directories(kzpocket_app
    PUBLIC include
    PRIVATE src host/export)
target_link_libraries(kzpocket_app
    PUBLIC SDL3::SDL3 nlohmann_json::nlohmann_json
    PRIVATE kzpocket_glyphware)
if(MSVC)
    target_compile_options(kzpocket_app PRIVATE /W3 /permissive-)
else()
    target_compile_options(kzpocket_app PRIVATE -Wall -Wextra)
endif()

# アプリの .pkb はこのホストの契約 (host/pocket.host.json) で作る。UI の設定から使えるように場所を出しておく
set(KZAPP_HOST_CONTRACT "${CMAKE_CURRENT_LIST_DIR}/host/pocket.host.json" CACHE INTERNAL "")

if(KZAPP_BUILD_EXAMPLES)
    add_subdirectory(examples/hello)
endif()
