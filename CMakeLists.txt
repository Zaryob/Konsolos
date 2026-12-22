cmake_minimum_required(VERSION 3.21)
project(konsolos VERSION 0.1.0 LANGUAGES C CXX)

# The minimum version is Qt 6.8 LTS (shipped with Raspberry Pi OS Trixie).
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Qml Quick Network)
qt_standard_project_setup()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# konsolos_add_translations(): helper that turns .po into .qm and embeds it.
list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cmake)
include(KonsolosTranslations)

option(KONSOLOS_BUILD_GREETER "Build the greetd login screen" ON)
option(KONSOLOS_BUILD_SYSMON  "Build the system monitor back end" ON)
option(KONSOLOS_BUILD_SSH     "Build the SSH server back end" ON)
option(KONSOLOS_BUILD_NETWORK "Build the network back end (NetworkManager + tools)" ON)
option(KONSOLOS_BUILD_FILES   "Build the file manager back end" ON)
option(KONSOLOS_BUILD_SHELL   "Build the Wayland compositor shell" ON)
option(KONSOLOS_BUILD_RETRO   "Build the libretro front end (konsolos-retro)" ON)
option(KONSOLOS_BUILD_TERM    "Build the terminal module" ON)

option(BUILD_TESTING "Build the tests" ON)

# Makes the tests in retro/ visible to ctest from the top build directory.
enable_testing()

add_subdirectory(common)
if(KONSOLOS_BUILD_GREETER)
    add_subdirectory(greeter)
endif()
if(KONSOLOS_BUILD_TERM)
    add_subdirectory(term)
endif()
if(KONSOLOS_BUILD_SYSMON)
    add_subdirectory(sysmon)
endif()
if(KONSOLOS_BUILD_SSH)
    add_subdirectory(ssh)
endif()
if(KONSOLOS_BUILD_NETWORK)
    add_subdirectory(network)
endif()
if(KONSOLOS_BUILD_FILES)
    add_subdirectory(files)
endif()
if(KONSOLOS_BUILD_SHELL)
    # The assistant runs inside the shell.
    add_subdirectory(assistant)
    # App framework: the UI kit, the runner and the "Uygulamalar" screen.
    add_subdirectory(ui)
    add_subdirectory(apps)
    add_subdirectory(media)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        add_subdirectory(pins)
    endif()
    add_subdirectory(shell)
endif()
if(KONSOLOS_BUILD_RETRO)
    add_subdirectory(retro)
endif()
