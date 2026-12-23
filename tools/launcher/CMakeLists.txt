# Launcher of the native build (docs/LAUNCHER.md). Dear ImGui 1.91.8 from the engine tree, its SDL3
# backends, libarchive 3.8.11 and pugixml 1.16 from build/deps (tools/fetch_deps.sh). Build:
#   cmake -S tools/launcher -B build/launcher -G Ninja -DCMAKE_CXX_COMPILER=clang++ && ninja -C build/launcher
cmake_minimum_required(VERSION 3.24)
project(xray_launcher C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)
set(IMGUI_DIR "${ROOT}/monolith/src/3rd party/imgui" CACHE PATH "Dear ImGui sources (engine tree)")
set(IMGUI_SDL3_DIR "${ROOT}/build/deps/imgui-sdl3-1.91.8" CACHE PATH "ImGui SDL3 backends")
if(NOT EXISTS "${IMGUI_SDL3_DIR}/imgui_impl_sdl3.cpp")
    message(FATAL_ERROR "ImGui SDL3 backends missing in ${IMGUI_SDL3_DIR} (run tools/fetch_deps.sh)")
endif()
find_package(SDL3 REQUIRED CONFIG)

# libarchive, static, for the Mods page's installs: zip and rar need nothing else, 7z and tar.xz the
# system's liblzma, tar.gz zlib, tar.zst libzstd (all three are on every distribution the release runs on).
# Its command line tools, tests and the formats a mod never comes in are off; so is OpenSSL (encrypted
# archives are refused anyway).
set(LIBARCHIVE_DIR "${ROOT}/build/deps/libarchive-3.8.11" CACHE PATH "libarchive sources")
if(NOT EXISTS "${LIBARCHIVE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "libarchive missing in ${LIBARCHIVE_DIR} (run tools/fetch_deps.sh)")
endif()
find_package(ZLIB REQUIRED)
find_package(LibLZMA REQUIRED)
foreach(opt BUILD_SHARED_LIBS ENABLE_OPENSSL ENABLE_MBEDTLS ENABLE_NETTLE ENABLE_MD ENABLE_LIBB2 ENABLE_LZ4 ENABLE_LZO
        ENABLE_BZip2 ENABLE_LIBXML2 ENABLE_BSDXML ENABLE_EXPAT ENABLE_WIN32_XMLLITE ENABLE_PCREPOSIX ENABLE_PCRE2POSIX
        ENABLE_LIBGCC ENABLE_CNG ENABLE_TAR ENABLE_CPIO ENABLE_CAT ENABLE_UNZIP ENABLE_XATTR ENABLE_ACL ENABLE_TEST
        ENABLE_INSTALL)
    set(${opt} OFF CACHE BOOL "" FORCE)
endforeach()
foreach(opt ENABLE_ZLIB ENABLE_LZMA ENABLE_ZSTD ENABLE_ICONV)
    set(${opt} ON CACHE BOOL "" FORCE)
endforeach()
add_subdirectory(${LIBARCHIVE_DIR} libarchive EXCLUDE_FROM_ALL SYSTEM)
# pugixml: the FOMOD installers' ModuleConfig.xml
set(PUGIXML_DIR "${ROOT}/build/deps/pugixml-1.16" CACHE PATH "pugixml sources")
if(NOT EXISTS "${PUGIXML_DIR}/src/pugixml.cpp")
    message(FATAL_ERROR "pugixml missing in ${PUGIXML_DIR} (run tools/fetch_deps.sh)")
endif()

add_executable(xray-launcher main.cpp core.cpp mo2.cpp mods_index.cpp mods_page.cpp mod_archive.cpp install.cpp gamma.cpp fomod.cpp saves.cpp ui.cpp probe.cpp ${PUGIXML_DIR}/src/pugixml.cpp
    ${IMGUI_DIR}/imgui.cpp ${IMGUI_DIR}/imgui_custom.cpp ${IMGUI_DIR}/imgui_draw.cpp ${IMGUI_DIR}/imgui_tables.cpp ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_SDL3_DIR}/imgui_impl_sdl3.cpp ${IMGUI_SDL3_DIR}/imgui_impl_sdlrenderer3.cpp)
# the application icon, built in: the window's icon and the one the menu entry installs (core.cpp)
set(ICON_PNG ${ROOT}/tools/packaging/xray-native-256.png)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${ICON_PNG})
file(READ ${ICON_PNG} ICON_HEX HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," ICON_BYTES "${ICON_HEX}")
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/gen/xray_icon.h.tmp
    "#pragma once\n// generated from tools/packaging/xray-native-256.png\ninline constexpr unsigned char kIconPng[] = {${ICON_BYTES}};\n")
file(COPY_FILE ${CMAKE_CURRENT_BINARY_DIR}/gen/xray_icon.h.tmp ${CMAKE_CURRENT_BINARY_DIR}/gen/xray_icon.h ONLY_IF_DIFFERENT)
# fonts, icons and the wordmark, built in as well (tools/packaging/make_launcher_assets.py makes them)
set(ASSETS "#pragma once\n// generated from tools/launcher/assets\n")
foreach(asset kFontTitle:title.ttf kFontText:text.ttf kFontTextBold:text-bold.ttf kFontIcons:icons.ttf kWordmarkPng:wordmark.png)
    string(REPLACE ":" ";" asset ${asset})
    list(GET asset 0 name)
    list(GET asset 1 file)
    set(file ${CMAKE_CURRENT_SOURCE_DIR}/assets/${file})
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${file})
    file(READ ${file} hex HEX)
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," bytes "${hex}")
    string(APPEND ASSETS "inline constexpr unsigned char ${name}[] = {${bytes}};\n")
endforeach()
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/gen/assets.h.tmp "${ASSETS}")
file(COPY_FILE ${CMAKE_CURRENT_BINARY_DIR}/gen/assets.h.tmp ${CMAKE_CURRENT_BINARY_DIR}/gen/assets.h ONLY_IF_DIFFERENT)
target_include_directories(xray-launcher PRIVATE ${IMGUI_DIR} ${IMGUI_SDL3_DIR} ${CMAKE_CURRENT_BINARY_DIR}/gen)
target_include_directories(xray-launcher SYSTEM PRIVATE ${LIBARCHIVE_DIR}/libarchive ${PUGIXML_DIR}/src)
target_link_libraries(xray-launcher PRIVATE SDL3::SDL3 archive_static ${CMAKE_DL_LIBS}) # probe.cpp dlopens the Vulkan loader
