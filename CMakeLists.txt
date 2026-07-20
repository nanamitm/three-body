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

find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets)

qt_standard_project_setup()

qt_add_executable(three-body
    src/main.cpp
    src/body.h
    src/simulation.h
    src/simulation.cpp
    src/simulationview.h
    src/simulationview.cpp
    src/mainwindow.h
    src/mainwindow.cpp
)

target_link_libraries(three-body PRIVATE Qt6::Widgets)

if(MSVC)
    target_compile_options(three-body PRIVATE /W4 /permissive-)
else()
    target_compile_options(three-body PRIVATE -Wall -Wextra -Wpedantic)
endif()

set_target_properties(three-body PROPERTIES
    WIN32_EXECUTABLE ON
    MACOSX_BUNDLE ON
)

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
