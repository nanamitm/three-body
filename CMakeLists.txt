cmake_minimum_required(VERSION 3.21)

project(three-body
    VERSION 0.1.0
    DESCRIPTION "Three-body problem simulator built with Qt 6"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

# 単独ビルド時のみ既定のビルド種別を補う。
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# wasm ではテストを実行できないので既定で外す。
if(EMSCRIPTEN)
    option(THREE_BODY_BUILD_TESTS "Build the test suite" OFF)
else()
    option(THREE_BODY_BUILD_TESTS "Build the test suite" ON)
endif()

find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets)

qt_standard_project_setup()

if(MSVC)
    add_compile_options(/W4 /permissive-)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# 物理と描画。テストからも使うので静的ライブラリに分けている。
add_library(three-body-core STATIC
    src/body.h
    src/simulation.h
    src/simulation.cpp
    src/simulationview.h
    src/simulationview.cpp
    src/i18n.h
    src/i18n.cpp
    src/mainwindow.h
    src/mainwindow.cpp
)
target_link_libraries(three-body-core PUBLIC Qt6::Widgets)
target_include_directories(three-body-core PUBLIC src)

qt_add_executable(three-body
    src/main.cpp
)

target_link_libraries(three-body PRIVATE three-body-core)

# アイコン。ウィンドウ用に Qt リソースへ埋め込み、Windows では exe にも付ける。
qt_add_resources(three-body "appicon"
    PREFIX "/"
    BASE resources
    FILES resources/app.ico
)
if(WIN32)
    target_sources(three-body PRIVATE resources/app.rc)
endif()

set_target_properties(three-body PROPERTIES
    WIN32_EXECUTABLE ON
    MACOSX_BUNDLE ON
)

# ===== WebAssembly 固有 =====
if(EMSCRIPTEN)
    # Qt wasm は DejaVu しか持たないので、日本語 UI 用のフォントを埋め込む。
    qt_add_resources(three-body "fonts"
        PREFIX "/fonts"
        BASE resources/fonts
        FILES resources/fonts/NotoSansJP-subset.ttf
    )

    set_target_properties(three-body PROPERTIES
        QT_WASM_INITIAL_MEMORY "64MB"
    )

    configure_file(${CMAKE_CURRENT_SOURCE_DIR}/wasm/index.html
                   ${CMAKE_CURRENT_BINARY_DIR}/index.html COPYONLY)
endif()

include(GNUInstallDirs)
install(TARGETS three-body
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

# `cmake --install` で Qt のランタイムを同梱する。
qt_generate_deploy_app_script(
    TARGET three-body
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})

if(THREE_BODY_BUILD_TESTS)
    find_package(Qt6 6.5 REQUIRED COMPONENTS Test)
    enable_testing()

    # Qt のエントリポイントラッパを挟むと Windows で標準出力が届かないので、
    # テストは素の add_executable で作る。
    add_executable(tst_simulation tests/tst_simulation.cpp)
    target_link_libraries(tst_simulation PRIVATE three-body-core Qt6::Test)

    add_test(NAME simulation COMMAND tst_simulation)
    # ヘッドレスな CI でも GUI テストを動かせるようにする。
    if(NOT WIN32 AND NOT APPLE)
        set_tests_properties(simulation PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    endif()
endif()

# 翻訳。.ts から .qm を作り、:/i18n/ 以下に埋め込む。
# .ts の更新は `cmake --build <dir> --target update_translations`。
# 翻訳の切り替えもテストするので、テスト実行ファイルにも同じ .qm を埋め込む。
# LinguistTools が無い環境でもビルドは通るようにする（その場合 UI は英語のみ）。
find_package(Qt6 6.5 QUIET COMPONENTS LinguistTools)
if(Qt6LinguistTools_FOUND)
    set(translation_targets three-body)
    if(TARGET tst_simulation)
        list(APPEND translation_targets tst_simulation)
    endif()
    qt_add_translations(
        TARGETS ${translation_targets}
        TS_FILES i18n/three-body_ja.ts
        RESOURCE_PREFIX "/i18n"
        LUPDATE_OPTIONS -no-obsolete
    )
else()
    message(WARNING "Qt LinguistTools not found: building without translations "
                    "(the UI will be English only).")
endif()
