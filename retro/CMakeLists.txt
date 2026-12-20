cmake_minimum_required(VERSION 3.21)
project(pt35-retro VERSION 0.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# A standalone build has no top-level CMakeLists that defines the helper.
if(NOT COMMAND konsolos_add_translations
   AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../cmake/KonsolosTranslations.cmake")
    include("${CMAKE_CURRENT_SOURCE_DIR}/../cmake/KonsolosTranslations.cmake")
endif()

# libretro.h: the header from libretro-common (MIT). It can be copied into the
# repository or pointed at with -DLIBRETRO_INCLUDE_DIR=...
set(LIBRETRO_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/libretro" CACHE PATH "libretro.h dizini")
if(NOT EXISTS "${LIBRETRO_INCLUDE_DIR}/libretro.h")
    message(FATAL_ERROR "libretro.h bulunamadı: ${LIBRETRO_INCLUDE_DIR}")
endif()

# Optional speexdsp; when found it becomes the default resampler.
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(SPEEXDSP QUIET IMPORTED_TARGET speexdsp)
endif()
option(PT35_USE_SPEEXDSP "speexdsp ile yeniden örnekle (bulunursa)" ON)

# Core host, audio pipeline and key mapping without Qt (used standalone by tests)
add_library(pt35retro_core STATIC
    src/core_host.cpp
    src/atomic_file.cpp
    src/audio_pipeline.cpp
    src/input_mapper.cpp)
target_include_directories(pt35retro_core PUBLIC src "${LIBRETRO_INCLUDE_DIR}")
target_link_libraries(pt35retro_core PUBLIC ${CMAKE_DL_LIBS})
if(PT35_USE_SPEEXDSP AND SPEEXDSP_FOUND)
    target_sources(pt35retro_core PRIVATE src/resampler_speex.cpp)
    target_compile_definitions(pt35retro_core PUBLIC PT35_HAVE_SPEEXDSP)
    target_link_libraries(pt35retro_core PUBLIC PkgConfig::SPEEXDSP)
    message(STATUS "pt35-retro: yeniden örnekleyici speexdsp")
else()
    message(STATUS "pt35-retro: yeniden örnekleyici kübik (speexdsp yok)")
endif()
set_target_properties(pt35retro_core PROPERTIES POSITION_INDEPENDENT_CODE ON)

option(PT35_BUILD_APP "Qt uygulamasını derle" ON)
if(PT35_BUILD_APP)
    # Raspberry Pi OS Bookworm ships Qt 6.4.2; Trixie 6.8. Lowest target is 6.4.
    # Qml/Network are needed by the shared PT35 module; Test by the tests.
    find_package(Qt6 6.4 REQUIRED COMPONENTS Gui Quick Qml Network Multimedia Test QuickControls2)
    qt_standard_project_setup()
    include(GNUInstallDirs)

    # Shared PT35 QML module (theme, status bar, hints). Not re-added when the
    # module already exists in a top-level build.
    if(NOT TARGET pt35common)
        add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../common" "${CMAKE_CURRENT_BINARY_DIR}/common")
    endif()

    # Session logic shared by the application and the tests.
    add_library(pt35retro_session STATIC src/session.cpp src/session.h)
    target_link_libraries(pt35retro_session PUBLIC pt35retro_core Qt6::Gui Qt6::Quick Qt6::Multimedia)
    set_target_properties(pt35retro_session PROPERTIES POSITION_INDEPENDENT_CODE ON)

    # QML module plus screen logic in one static library: the application and
    # ui_test link the same target, so the test drives the real Main.qml wiring.
    qt_add_library(pt35retro_ui STATIC
        src/app_controller.cpp
        src/retro_view.cpp
        src/audio_output.cpp
        src/game_library.cpp
        src/game_library.h
        src/ui_setup.cpp
        src/ui_setup.h)
    set_target_properties(pt35retro_ui PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_include_directories(pt35retro_ui PUBLIC src)
    target_link_libraries(pt35retro_ui PUBLIC
        pt35retro_session Qt6::Gui Qt6::Quick Qt6::QuickControls2 Qt6::Multimedia
        pt35common pt35commonplugin)
    qt_add_qml_module(pt35retro_ui
        URI Pt35Retro
        VERSION 1.0
        QML_FILES
            qml/Main.qml
            qml/PauseOverlay.qml
            qml/MenuRow.qml
            qml/MenuHints.qml
            qml/MenuIcon.qml
            qml/SlotCard.qml
            qml/SystemsScreen.qml
            qml/GamesScreen.qml
            qml/SystemIcon.qml
            qml/SystemCard.qml
            qml/GameRow.qml
            qml/GameDetail.qml
            qml/StatBox.qml
            qml/StarIcon.qml
            qml/FilterChip.qml
        SOURCES src/session.h src/retro_view.h src/audio_output.h src/app_controller.h
        RESOURCES config/input.json
        RESOURCE_PREFIX /
    )

    # Static QML module: link its plugin when Qt created one as a static library.
    set(PT35_UI_PLUGIN "")
    if(TARGET pt35retro_uiplugin)
        get_target_property(_pt35_ui_plugin_type pt35retro_uiplugin TYPE)
        if(_pt35_ui_plugin_type STREQUAL "STATIC_LIBRARY")
            set(PT35_UI_PLUGIN pt35retro_uiplugin)
        endif()
    endif()

    qt_add_executable(pt35-retro src/main.cpp)
    target_link_libraries(pt35-retro PRIVATE pt35retro_ui ${PT35_UI_PLUGIN})
    konsolos_add_translations(pt35-retro)

    install(TARGETS pt35-retro RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()

option(PT35_RETRO_BUILD_TESTS "Testleri derle" ON)
if(PT35_RETRO_BUILD_TESTS)
    # Tests: our own small test core plus headless drivers for the host.
    add_library(pt35_test_core MODULE tests/test_core.c)
    target_include_directories(pt35_test_core PRIVATE "${LIBRETRO_INCLUDE_DIR}")
    set_target_properties(pt35_test_core PROPERTIES PREFIX "" OUTPUT_NAME "pt35_test_libretro")

    add_executable(host_test tests/host_test.cpp)
    target_link_libraries(host_test PRIVATE pt35retro_core)

    add_executable(audio_test tests/audio_test.cpp)
    target_link_libraries(audio_test PRIVATE pt35retro_core)

    add_executable(input_test tests/input_test.cpp)
    target_link_libraries(input_test PRIVATE pt35retro_core)

    if(PROJECT_IS_TOP_LEVEL)
        enable_testing()
    endif()

    if(PT35_BUILD_APP)
        add_executable(session_test tests/session_test.cpp)
        target_link_libraries(session_test PRIVATE
            pt35retro_session pt35retro_core Qt6::Gui Qt6::Quick Qt6::Multimedia)
        file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/session_test_home")
        add_test(NAME session_test COMMAND session_test $<TARGET_FILE:pt35_test_core>)
        set_tests_properties(session_test PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;HOME=${CMAKE_CURRENT_BINARY_DIR}/session_test_home")

        # Game library: Qt Core and atomic writes only.
        add_executable(library_test
            tests/library_test.cpp
            src/game_library.cpp
            src/game_library.h)
        target_link_libraries(library_test PRIVATE pt35retro_core Qt6::Core)
        add_test(NAME library_test COMMAND library_test)

        # Application flow: play from the library, save and quit, reload the core.
        add_executable(app_test
            tests/app_test.cpp
            src/app_controller.cpp
            src/app_controller.h
            src/audio_output.cpp
            src/game_library.cpp
            src/game_library.h)
        target_link_libraries(app_test PRIVATE
            pt35retro_session pt35retro_core
            Qt6::Gui Qt6::Quick Qt6::Multimedia Qt6::Test)
        add_test(NAME app_test COMMAND app_test $<TARGET_FILE:pt35_test_core>)
        set_tests_properties(app_test PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;PT35_AUDIO=null")

        # End to end: keyboard navigation through the real QML screens.
        qt_add_executable(ui_test tests/ui_test.cpp)
        target_link_libraries(ui_test PRIVATE
            pt35retro_ui ${PT35_UI_PLUGIN}
            pt35retro_session pt35retro_core
            Qt6::Gui Qt6::Quick Qt6::Qml Qt6::QuickControls2 Qt6::Multimedia Qt6::Test)
        add_test(NAME ui_test COMMAND ui_test $<TARGET_FILE:pt35_test_core>)
        set_tests_properties(ui_test PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;PT35_AUDIO=null")
    endif()

    add_test(NAME host_test COMMAND host_test $<TARGET_FILE:pt35_test_core>)
    add_test(NAME audio_test COMMAND audio_test)
    add_test(NAME input_test COMMAND input_test)

    # Optional: end-to-end test with the real FCEUmm core.
    set(PT35_FCEUMM_CORE "" CACHE FILEPATH "FCEUmm çekirdeği (isteğe bağlı gerçek çekirdek testi)")
    if(PT35_FCEUMM_CORE)
        add_executable(fceumm_test tests/fceumm_test.cpp)
        target_link_libraries(fceumm_test PRIVATE pt35retro_core)
        add_test(NAME fceumm_test COMMAND fceumm_test "${PT35_FCEUMM_CORE}")

        if(TARGET app_test)
            add_test(NAME app_test_fceumm
                     COMMAND app_test "${PT35_FCEUMM_CORE}" "@nesrom")
            set_tests_properties(app_test_fceumm PROPERTIES
                ENVIRONMENT "QT_QPA_PLATFORM=offscreen;PT35_AUDIO=null")
        endif()
    endif()
endif()
