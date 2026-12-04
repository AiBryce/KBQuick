cmake_minimum_required(VERSION 3.16)
project(KBQuick VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
# Compile resources/resources.qrc (window/tray icon ":/ICON_500x500.png")
set(CMAKE_AUTORCC ON)

# Default Qt 6.8.3 location, used only as a fallback: list(APPEND) keeps any
# -DCMAKE_PREFIX_PATH passed on the command line in front of it, whereas set()
# would silently override it
list(APPEND CMAKE_PREFIX_PATH "C:/Qt/6.8.3/msvc2022_64")

# ── Logging Compilation Switch ─────────────────────────────────────
# ON  = Debug mode, enable spdlog logging output, link spdlog + fmt
# OFF = Release mode, disable all logging code, zero overhead, no linking to spdlog + fmt
# After switching, you must re-run cmake -B build; cannot just run cmake --build
option(KBQUICK_ENABLE_LOGGING "Enable spdlog-based logging (OFF for zero-overhead release)" ON)

find_package(Qt6 REQUIRED COMPONENTS
    Widgets
    Core
    Gui
)

file(GLOB_RECURSE CORE_SOURCES
    "core/*.cpp"
)

file(GLOB_RECURSE STORAGE_SOURCES
    "storage/*.cpp"
)

file(GLOB_RECURSE UI_SOURCES
    "ui/*.cpp"
)

file(GLOB_RECURSE APP_SOURCES
    "app/*.cpp"
)

file(GLOB_RECURSE PLATFORM_SOURCES
    "platform/*.cpp"
)

file(GLOB_RECURSE MARKDOWN_SOURCES
    "markdown/*.cpp"
)

file(GLOB_RECURSE EDITOR_SOURCES
    "editor/*.cpp"
)

file(GLOB_RECURSE PREVIEW_SOURCES
    "preview/*.cpp"
)

file(GLOB_RECURSE CLIPBOARD_SOURCES
    "clipboard/*.cpp"
)

# ── Third-party Libraries ──────────────────────────────────────────
set(BUILD_SHARED_LIBS OFF)
set(CMARK_TESTS OFF CACHE BOOL "" FORCE)
set(CMARK_SHARED OFF CACHE BOOL "" FORCE)
set(CMARK_STATIC ON CACHE BOOL "" FORCE)
add_subdirectory(third_party/cmark-gfm-0.29.0.gfm.13 EXCLUDE_FROM_ALL)

if(KBQUICK_ENABLE_LOGGING)
    set(FMT_MASTER_PROJECT OFF)
    set(FMT_TEST OFF)
    add_subdirectory(third_party/fmt-12.1.0 EXCLUDE_FROM_ALL)

    set(SPDLOG_FMT_EXTERNAL ON)
    set(SPDLOG_BUILD_TESTS OFF)
    set(SPDLOG_BUILD_EXAMPLE OFF)
    # Open log files with wide-char (UTF-16) paths so an install directory
    # containing non-ASCII characters (e.g. Chinese) still gets a log file
    set(SPDLOG_WCHAR_FILENAMES ON)
    add_subdirectory(third_party/spdlog-1.17.0 EXCLUDE_FROM_ALL)
endif()

add_subdirectory(third_party/QScintilla_src-2.14.1/src EXCLUDE_FROM_ALL)
# ──────────────────────────────────────────────────────

add_executable(KBQuick WIN32
    main.cpp
    resources/KBQuick.rc
    resources/resources.qrc
    ${CORE_SOURCES}
    ${STORAGE_SOURCES}
    ${UI_SOURCES}
    ${APP_SOURCES}
    ${PLATFORM_SOURCES}
    ${MARKDOWN_SOURCES}
    ${EDITOR_SOURCES}
    ${PREVIEW_SOURCES}
    ${CLIPBOARD_SOURCES}
)

target_include_directories(KBQuick PRIVATE
    ${CMAKE_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/third_party/cmark-gfm-0.29.0.gfm.13/src
    ${CMAKE_SOURCE_DIR}/third_party/cmark-gfm-0.29.0.gfm.13/extensions
    ${CMAKE_BINARY_DIR}/third_party/cmark-gfm-0.29.0.gfm.13/src
)

if(KBQUICK_ENABLE_LOGGING)
    target_include_directories(KBQuick PRIVATE
        ${CMAKE_SOURCE_DIR}/third_party/spdlog-1.17.0/include
        ${CMAKE_SOURCE_DIR}/third_party/fmt-12.1.0/include
    )
    target_compile_definitions(KBQuick PRIVATE KBQUICK_ENABLE_LOGGING=1)
endif()

target_link_libraries(KBQuick PRIVATE
    Qt6::Widgets
    Qt6::Core
    Qt6::Gui
    libcmark-gfm_static
    libcmark-gfm-extensions_static
    qscintilla
)

if(WIN32)
    target_link_libraries(KBQuick PRIVATE shell32)
endif()

if(KBQUICK_ENABLE_LOGGING)
    target_link_libraries(KBQuick PRIVATE
        fmt::fmt
        spdlog::spdlog
    )
endif()

# ── windeployqt Minimal Deploy Qt Runtime ──────────────────
# Look next to the Qt that find_package() actually picked (Qt6_DIR = <prefix>/lib/cmake/Qt6)
get_filename_component(KBQUICK_QT_BIN_DIR "${Qt6_DIR}/../../../bin" ABSOLUTE)
find_program(WINDEPLOYQT_EXECUTABLE windeployqt
    HINTS "${KBQUICK_QT_BIN_DIR}" "C:/Qt/6.8.3/msvc2022_64/bin"
    REQUIRED
)

add_custom_command(TARGET KBQuick POST_BUILD
    COMMAND "${WINDEPLOYQT_EXECUTABLE}"
        "$<TARGET_FILE:KBQuick>"
        --no-compiler-runtime
        --no-system-d3d-compiler
        --no-opengl-sw
    COMMENT "Deploying Qt DLLs via windeployqt..."
)

# ── Deploy runtime/ Preview Resources ──────────────────
set(RUNTIME_SOURCE_DIR "${CMAKE_SOURCE_DIR}/runtime")
set(RUNTIME_OUTPUT_DIR "$<TARGET_FILE_DIR:KBQuick>/runtime")

add_custom_command(TARGET KBQuick POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${RUNTIME_SOURCE_DIR}"
        "${RUNTIME_OUTPUT_DIR}"
    COMMENT "Deploying runtime/ preview resources..."
)