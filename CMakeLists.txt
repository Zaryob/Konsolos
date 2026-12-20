cmake_minimum_required(VERSION 3.21)
project(pt35-desktop VERSION 0.1.0 LANGUAGES CXX)

# Raspberry Pi OS Trixie Qt 6.8 ile gelir; iskelet Qt 6.4 ile de derlenir.
find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Qml Quick Network)
qt_standard_project_setup()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(PT35_BUILD_GREETER "greetd için giriş ekranını derle" ON)
option(PT35_BUILD_SHELL   "Wayland kompozitör kabuğunu derle" ON)

add_subdirectory(common)
if(PT35_BUILD_GREETER)
    add_subdirectory(greeter)
endif()
if(PT35_BUILD_SHELL)
    add_subdirectory(shell)
endif()
