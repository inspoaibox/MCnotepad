cmake_minimum_required(VERSION 3.24)
project(MCnotepad VERSION 0.4.3 LANGUAGES C CXX RC)

include(CTest)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Chinese -> pinyin (Apache-2.0), built as a static library.
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(CPP_PINYIN_INSTALL OFF CACHE BOOL "" FORCE)
set(CPP_PINYIN_BUILD_TESTS OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/cpp-pinyin EXCLUDE_FROM_ALL)

# Simplified <-> Traditional Chinese (Apache-2.0). Library only: MCnotepad
# ships plain-text dictionaries in resources/opencc, so the dictionary build
# pipeline and command-line tools are not needed.
set(OPENCC_BUILD_TOOLS OFF CACHE BOOL "" FORCE)
set(OPENCC_BUILD_DATA OFF CACHE BOOL "" FORCE)
set(OPENCC_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
set(ENABLE_GTEST OFF CACHE BOOL "" FORCE)
set(ENABLE_BENCHMARK OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/opencc EXCLUDE_FROM_ALL)

# Faker C++ (MIT) supplies locale-aware person, address, commerce, internet,
# lorem and identifier data for the Data menu.
set(FAKER_BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(FAKER_CODE_COVERAGE OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/faker-cxx EXCLUDE_FROM_ALL)

# Duktape embeds the JavaScript runtime used by the bundled Showdown converter.
# Only the amalgamated engine is compiled; no shell, filesystem or networking
# bindings are enabled.
add_library(duktape STATIC
    third_party/duktape-2.7.0/src/duktape.c
)
target_include_directories(duktape PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/third_party/duktape-2.7.0/src)
if(MSVC)
    target_compile_options(duktape PRIVATE /W0 /wd4244 /wd4267 /wd4996 /wd4706)
endif()
if(MSVC)
    # Vendored sources are UTF-8; don't let MSVC read them as the ANSI code page.
    foreach(_vendored libopencc marisa cpp-pinyin faker-cxx)
        if(TARGET ${_vendored})
            target_compile_options(${_vendored} PRIVATE /utf-8 /W0)
        endif()
    endforeach()
endif()

# Scintilla (HPND-style license, third_party/scintilla/License.txt): the
# editing component of document tabs. Built as a static library; no lexers
# (MCnotepad colours text with its own lexer through container styling).
file(GLOB SCINTILLA_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/third_party/scintilla/src/*.cxx)
add_library(scintilla STATIC ${SCINTILLA_SOURCES}
    third_party/scintilla/win32/PlatWin.cxx
    third_party/scintilla/win32/ScintillaWin.cxx
    third_party/scintilla/win32/HanjaDic.cxx
    third_party/scintilla/win32/ListBox.cxx
    third_party/scintilla/win32/SurfaceGDI.cxx
    third_party/scintilla/win32/SurfaceD2D.cxx
)
target_include_directories(scintilla PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/third_party/scintilla/include
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/third_party/scintilla/src ${CMAKE_CURRENT_SOURCE_DIR}/third_party/scintilla/win32)
target_compile_definitions(scintilla PRIVATE UNICODE _UNICODE NOMINMAX STATIC_BUILD _CRT_SECURE_NO_DEPRECATE _SCL_SECURE_NO_WARNINGS)
target_link_libraries(scintilla PUBLIC imm32 ole32 oleaut32 uuid gdi32 user32 msimg32)
if(MSVC)
    target_compile_options(scintilla PRIVATE /W0 /utf-8 /EHsc)
endif()

add_executable(MCnotepad WIN32
    src/main.cpp
    resources/app.rc
)

# Version stamp. Development builds (the default) say so in the title bar and
# keep their data apart from the installed / portable app; package.ps1
# configures a separate build with MCNOTEPAD_RELEASE=ON and the git commit.
set(MCNOTEPAD_RELEASE OFF CACHE BOOL "Release build made by package.ps1")
set(MCNOTEPAD_BUILD_ID "dev" CACHE STRING "Build identifier shown in About (git commit for releases)")
if(MCNOTEPAD_RELEASE)
    set(MCNOTEPAD_RELEASE_VALUE 1)
else()
    set(MCNOTEPAD_RELEASE_VALUE 0)
endif()
configure_file(src/version.h.in ${CMAKE_CURRENT_BINARY_DIR}/generated/version.h @ONLY)
target_include_directories(MCnotepad PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)

# src/main.cpp includes the ordered parts in src/parts/ as one translation
# unit. They are listed here for IDEs and dependency tracking only.
file(GLOB MCNOTEPAD_PARTS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/parts/*.cpp)
target_sources(MCnotepad PRIVATE ${MCNOTEPAD_PARTS})
set_source_files_properties(${MCNOTEPAD_PARTS} PROPERTIES HEADER_FILE_ONLY TRUE)

target_compile_definitions(MCnotepad PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(MCnotepad PRIVATE comctl32 comdlg32 shlwapi advapi32 dwmapi uxtheme crypt32 bcrypt cpp-pinyin::cpp-pinyin OpenCC::OpenCC faker-cxx duktape scintilla)

target_include_directories(MCnotepad PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/resources
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/webview2/include)

if(MSVC)
    target_compile_options(MCnotepad PRIVATE /W4 /permissive- /EHsc /utf-8)
    target_link_options(MCnotepad PRIVATE /SUBSYSTEM:WINDOWS)
else()
    target_compile_options(MCnotepad PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_custom_command(TARGET MCnotepad POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/resources
            $<TARGET_FILE_DIR:MCnotepad>/resources
)

# Markdown / HTML preview: the WebView2 loader is loaded at runtime from the exe folder.
add_custom_command(TARGET MCnotepad POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${CMAKE_CURRENT_SOURCE_DIR}/third_party/webview2/x64/WebView2Loader.dll
            $<TARGET_FILE_DIR:MCnotepad>/WebView2Loader.dll
)

# Pinyin dictionaries are read at runtime from <exe dir>/dict/mandarin.
add_custom_command(TARGET MCnotepad POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/third_party/cpp-pinyin/res/dict/mandarin
            $<TARGET_FILE_DIR:MCnotepad>/dict/mandarin
)

if(BUILD_TESTING)
    add_test(NAME MCnotepad.self_test COMMAND MCnotepad --self-test)
endif()
