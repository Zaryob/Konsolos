cmake_minimum_required(VERSION 3.21)
project(konsolos VERSION 0.1.0 LANGUAGES C CXX)

# En düşük sürüm Qt 6.8 LTS (Raspberry Pi OS Trixie ile gelir).
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Qml Quick Network)
qt_standard_project_setup()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# konsolos_add_translations(): .po -> .qm gömme yardımcısı.
list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cmake)
include(KonsolosTranslations)

option(KONSOLOS_BUILD_GREETER "greetd için giriş ekranını derle" ON)
option(KONSOLOS_BUILD_SYSMON  "Sistem izleme arka ucunu derle" ON)
option(KONSOLOS_BUILD_SSH     "SSH sunucu arka ucunu derle" ON)
option(KONSOLOS_BUILD_NETWORK "Ağ arka ucunu (NetworkManager + araçlar) derle" ON)
option(KONSOLOS_BUILD_FILES   "Dosya yöneticisi arka ucunu derle" ON)
option(KONSOLOS_BUILD_SHELL   "Wayland kompozitör kabuğunu derle" ON)
option(KONSOLOS_BUILD_RETRO   "libretro ön yüzünü (konsolos-retro) derle" ON)
option(KONSOLOS_BUILD_TERM    "Sekmeli terminali (konsolos-term) derle" ON)

# retro/ testleri kök derleme dizininden ctest ile görülsün.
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
    add_subdirectory(shell)
endif()
if(KONSOLOS_BUILD_RETRO)
    add_subdirectory(retro)
endif()
