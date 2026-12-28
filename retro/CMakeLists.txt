cmake_minimum_required(VERSION 3.21)
project(konsolos-retro VERSION 0.1 LANGUAGES C CXX)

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
    message(FATAL_ERROR "libretro.h not found: ${LIBRETRO_INCLUDE_DIR}")
endif()

# Optional speexdsp; when found it becomes the default resampler.
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(SPEEXDSP QUIET IMPORTED_TARGET speexdsp)
endif()
option(KONSOLOS_USE_SPEEXDSP "Resample with speexdsp if it is found" ON)

# Core host, audio pipeline and key mapping without Qt (used standalone by tests)
add_library(konsolosretro_core STATIC
    src/core_host.cpp
    src/atomic_file.cpp
    src/audio_pipeline.cpp
    src/input_mapper.cpp
    src/frame_pacer.cpp
    src/rewind_buffer.cpp)
target_include_directories(konsolosretro_core PUBLIC src "${LIBRETRO_INCLUDE_DIR}")
target_link_libraries(konsolosretro_core PUBLIC ${CMAKE_DL_LIBS})
if(KONSOLOS_USE_SPEEXDSP AND SPEEXDSP_FOUND)
    target_sources(konsolosretro_core PRIVATE src/resampler_speex.cpp)
    target_compile_definitions(konsolosretro_core PUBLIC KONSOLOS_HAVE_SPEEXDSP)
    target_link_libraries(konsolosretro_core PUBLIC PkgConfig::SPEEXDSP)
    message(STATUS "konsolos-retro: resampler: speexdsp")
else()
    message(STATUS "konsolos-retro: resampler: cubic (speexdsp not found)")
endif()
set_target_properties(konsolosretro_core PROPERTIES POSITION_INDEPENDENT_CODE ON)

option(KONSOLOS_BUILD_APP "Build the Qt application" ON)
if(KONSOLOS_BUILD_APP)
    # The minimum version is Qt 6.8 LTS (shipped with Raspberry Pi OS Trixie).
    # Qml/Network are needed by the shared Konsolos.Common module; Test by the tests.
    find_package(Qt6 6.8 REQUIRED COMPONENTS Gui Quick Qml Network Multimedia Test QuickControls2 ShaderTools)
    qt_standard_project_setup()
    include(GNUInstallDirs)

    # Shared Konsolos.Common QML module (theme, status bar, hints). Not re-added when the
    # module already exists in a top-level build.
    if(NOT TARGET konsoloscommon)
        add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../common" "${CMAKE_CURRENT_BINARY_DIR}/common")
    endif()

    add_library(konsolosretro_session STATIC
        src/session.cpp
        src/session.h
        src/savepaths.cpp
        src/savepaths.h
        src/key_layout.cpp
        src/key_layout.h
        src/cheat_list.cpp
        src/cheat_list.h
        src/achievements.cpp
        src/achievements.h
        src/hw_render.cpp
        src/hw_render.h)
    target_link_libraries(konsolosretro_session PUBLIC
        konsolosretro_core Qt6::Gui Qt6::Quick Qt6::Multimedia Qt6::Network)
    target_compile_definitions(konsolosretro_session PRIVATE KONSOLOS_VERSION="${CMAKE_PROJECT_VERSION}")
    # RetroAchievements. Debian has the library without a pkg-config file. libchdr is only
    # needed to recognise discs in CHD files.
    find_library(RCHEEVOS_LIBRARY NAMES rcheevos librcheevos.a rcheevoslib.a)
    find_path(RCHEEVOS_INCLUDE_DIR rcheevos/rc_client.h)
    find_library(CHDR_LIBRARY NAMES chdr)
    find_path(CHDR_INCLUDE_DIR libchdr/chd.h)
    if(RCHEEVOS_LIBRARY AND RCHEEVOS_INCLUDE_DIR)
        target_sources(konsolosretro_session PRIVATE src/game_hash.cpp src/game_hash.h)
        target_include_directories(konsolosretro_session PRIVATE "${RCHEEVOS_INCLUDE_DIR}")
        target_link_libraries(konsolosretro_session PRIVATE "${RCHEEVOS_LIBRARY}")
        target_compile_definitions(konsolosretro_session PRIVATE KONSOLOS_HAVE_RCHEEVOS)
        if(CHDR_LIBRARY AND CHDR_INCLUDE_DIR)
            target_include_directories(konsolosretro_session PRIVATE "${CHDR_INCLUDE_DIR}")
            target_link_libraries(konsolosretro_session PRIVATE "${CHDR_LIBRARY}")
            target_compile_definitions(konsolosretro_session PRIVATE KONSOLOS_HAVE_CHDR)
        endif()
    else()
        message(STATUS "konsolos-retro: no achievements (librcheevos not found)")
    endif()
    set_target_properties(konsolosretro_session PROPERTIES POSITION_INDEPENDENT_CODE ON)

    # Controllers. SDL 2 is on the device anyway, mpv needs it.
    if(PkgConfig_FOUND)
        pkg_check_modules(SDL2 QUIET IMPORTED_TARGET sdl2)
    endif()
    add_library(konsolosretro_gamepads STATIC src/gamepads.cpp src/gamepads.h)
    target_include_directories(konsolosretro_gamepads PUBLIC src PRIVATE "${LIBRETRO_INCLUDE_DIR}")
    target_link_libraries(konsolosretro_gamepads PUBLIC Qt6::Core)
    set_target_properties(konsolosretro_gamepads PROPERTIES POSITION_INDEPENDENT_CODE ON)
    if(SDL2_FOUND)
        target_link_libraries(konsolosretro_gamepads PRIVATE PkgConfig::SDL2)
        target_compile_definitions(konsolosretro_gamepads PRIVATE KONSOLOS_HAVE_SDL)
    else()
        message(STATUS "konsolos-retro: no controllers (sdl2 not found)")
    endif()

    # QML module plus screen logic in one static library: the application and
    # ui_test link the same target, so the test drives the real Main.qml wiring.
    qt_add_library(konsolosretro_ui STATIC
        src/app_controller.cpp
        src/retro_view.cpp
        src/audio_output.cpp
        src/emulator_manager.cpp
        src/emulator_manager.h
        src/game_library.cpp
        src/game_library.h
        src/ui_setup.cpp
        src/ui_setup.h)
    set_target_properties(konsolosretro_ui PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_include_directories(konsolosretro_ui PUBLIC src)
    target_link_libraries(konsolosretro_ui PUBLIC
        konsolosretro_session konsolosretro_gamepads
        Qt6::Gui Qt6::Quick Qt6::QuickControls2 Qt6::Multimedia
        konsoloscommon konsoloscommonplugin)
    qt_add_qml_module(konsolosretro_ui
        URI KonsolosRetro
        VERSION 1.0
        QML_FILES
            qml/Main.qml
            qml/PauseOverlay.qml
            qml/KeysScreen.qml
            qml/CheatsScreen.qml
            qml/AchievementsScreen.qml
            qml/AchievementCard.qml
            qml/MenuPage.qml
            qml/MenuForm.qml
            qml/SoundDelayDialog.qml
            qml/MenuRow.qml
            qml/MenuHints.qml
            qml/MenuIcon.qml
            qml/SlotCard.qml
            qml/SystemsScreen.qml
            qml/GamesScreen.qml
            qml/EmulatorsScreen.qml
            qml/EmulatorRow.qml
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

    # The picture of an old television. The versions have to be those of Qt's own vertex shader.
    qt_add_shaders(konsolosretro_ui "konsolosretro_shaders"
        PREFIX "/KonsolosRetro"
        GLSL "100es,120,150"
        FILES shaders/crt.frag)

    # Static QML module: link its plugin when Qt created one as a static library.
    set(KONSOLOS_UI_PLUGIN "")
    if(TARGET konsolosretro_uiplugin)
        get_target_property(_konsolos_ui_plugin_type konsolosretro_uiplugin TYPE)
        if(_konsolos_ui_plugin_type STREQUAL "STATIC_LIBRARY")
            set(KONSOLOS_UI_PLUGIN konsolosretro_uiplugin)
        endif()
    endif()

    qt_add_executable(konsolos-retro src/main.cpp src/gamestatebus.h src/gamestatebus.cpp)
    target_link_libraries(konsolos-retro PRIVATE konsolosretro_ui ${KONSOLOS_UI_PLUGIN})
    # Game state for the shell over D-Bus; optional so other platforms still build.
    find_package(Qt6 QUIET COMPONENTS DBus)
    if(TARGET Qt6::DBus)
        target_link_libraries(konsolos-retro PRIVATE Qt6::DBus)
        target_compile_definitions(konsolos-retro PRIVATE KONSOLOS_HAVE_DBUS)
    endif()
    konsolos_add_translations(konsolos-retro)

    install(TARGETS konsolos-retro RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()

option(KONSOLOS_RETRO_BUILD_TESTS "Build the tests" ON)
if(KONSOLOS_RETRO_BUILD_TESTS)
    # Tests: our own small test core plus headless drivers for the host.
    add_library(konsolos_test_core MODULE tests/test_core.c)
    target_include_directories(konsolos_test_core PRIVATE "${LIBRETRO_INCLUDE_DIR}")
    set_target_properties(konsolos_test_core PROPERTIES PREFIX "" OUTPUT_NAME "konsolos_test_libretro")

    # GPU core: asks for OPENGLES3 and draws a frame of one colour with a corner mark.
    add_library(konsolos_hw_test_core MODULE tests/test_hw_core.c)
    target_include_directories(konsolos_hw_test_core PRIVATE "${LIBRETRO_INCLUDE_DIR}")
    set_target_properties(konsolos_hw_test_core PROPERTIES PREFIX "" OUTPUT_NAME "konsolos_hw_test_libretro")

    add_executable(host_test tests/host_test.cpp)
    target_link_libraries(host_test PRIVATE konsolosretro_core)

    add_executable(audio_test tests/audio_test.cpp)
    target_link_libraries(audio_test PRIVATE konsolosretro_core)

    add_executable(input_test tests/input_test.cpp)
    target_link_libraries(input_test PRIVATE konsolosretro_core)

    # Frame pacer: no Qt, plain C++.
    add_executable(pacer_test tests/pacer_test.cpp)
    target_link_libraries(pacer_test PRIVATE konsolosretro_core)

    # Rewinding: no Qt, plain C++.
    add_executable(rewind_test tests/rewind_test.cpp)
    target_link_libraries(rewind_test PRIVATE konsolosretro_core)

    if(PROJECT_IS_TOP_LEVEL)
        enable_testing()
    endif()

    if(KONSOLOS_BUILD_APP)
        add_executable(session_test tests/session_test.cpp)
        target_link_libraries(session_test PRIVATE
            konsolosretro_ui ${KONSOLOS_UI_PLUGIN}
            konsolosretro_session konsolosretro_core
            Qt6::Gui Qt6::Quick Qt6::Qml Qt6::QuickControls2 Qt6::Multimedia)
        file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/session_test_home")
        add_test(NAME session_test COMMAND session_test $<TARGET_FILE:konsolos_test_core>)
        set_tests_properties(session_test PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;HOME=${CMAKE_CURRENT_BINARY_DIR}/session_test_home")

        # Game library: Qt Core and atomic writes only.
        add_executable(library_test
            tests/library_test.cpp
            src/game_library.cpp
            src/game_library.h
            src/savepaths.cpp
            src/savepaths.h)
        target_link_libraries(library_test PRIVATE konsolosretro_core Qt6::Core)
        add_test(NAME library_test COMMAND library_test)

        # Application flow: play from the library, save and quit, reload the core.
        add_executable(app_test
            tests/app_test.cpp
            src/app_controller.cpp
            src/app_controller.h
            src/audio_output.cpp
            src/emulator_manager.cpp
            src/emulator_manager.h
            src/game_library.cpp
            src/game_library.h)
        target_link_libraries(app_test PRIVATE
            konsolosretro_session konsolosretro_gamepads konsolosretro_core
            Qt6::Gui Qt6::Quick Qt6::Multimedia Qt6::Test)
        add_test(NAME app_test COMMAND app_test $<TARGET_FILE:konsolos_test_core>)
        set_tests_properties(app_test PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;KONSOLOS_AUDIO=null")

        # Which key is which button: the layers, and the screen in the menu.
        qt_add_executable(keys_test tests/keys_test.cpp)
        target_link_libraries(keys_test PRIVATE
            konsolosretro_ui ${KONSOLOS_UI_PLUGIN}
            konsolosretro_session konsolosretro_core
            Qt6::Gui Qt6::Quick Qt6::Qml Qt6::QuickControls2 Qt6::Multimedia Qt6::Test)
        target_compile_definitions(keys_test PRIVATE
            KONSOLOS_INPUT_JSON="${CMAKE_CURRENT_SOURCE_DIR}/config/input.json"
            KONSOLOS_TEST_CORE="$<TARGET_FILE:konsolos_test_core>")
        add_dependencies(keys_test konsolos_test_core)
        file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/keys_test_home")
        add_test(NAME keys_test COMMAND keys_test)
        set_tests_properties(keys_test PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;HOME=${CMAKE_CURRENT_BINARY_DIR}/keys_test_home")

        # Cheat codes: the file, the core and the screen.
        qt_add_executable(cheats_test tests/cheats_test.cpp)
        target_link_libraries(cheats_test PRIVATE
            konsolosretro_ui ${KONSOLOS_UI_PLUGIN}
            konsolosretro_session konsolosretro_core
            Qt6::Gui Qt6::Quick Qt6::Qml Qt6::QuickControls2 Qt6::Multimedia Qt6::Test)
        target_compile_definitions(cheats_test PRIVATE
            KONSOLOS_TEST_CORE="$<TARGET_FILE:konsolos_test_core>")
        add_dependencies(cheats_test konsolos_test_core)
        add_test(NAME cheats_test COMMAND cheats_test)
        set_tests_properties(cheats_test PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;KONSOLOS_AUDIO=null")

        # Achievements, against a stand-in for the site.
        if(RCHEEVOS_LIBRARY AND RCHEEVOS_INCLUDE_DIR)
            qt_add_executable(achievements_test tests/achievements_test.cpp)
            target_link_libraries(achievements_test PRIVATE
                konsolosretro_ui ${KONSOLOS_UI_PLUGIN}
                konsolosretro_session konsolosretro_core
                Qt6::Gui Qt6::Quick Qt6::Qml Qt6::QuickControls2 Qt6::Multimedia Qt6::Network Qt6::Test)
            target_compile_definitions(achievements_test PRIVATE
                KONSOLOS_TEST_CORE="$<TARGET_FILE:konsolos_test_core>")
            add_dependencies(achievements_test konsolos_test_core)
            add_test(NAME achievements_test COMMAND achievements_test)
            set_tests_properties(achievements_test PROPERTIES
                ENVIRONMENT "QT_QPA_PLATFORM=offscreen;KONSOLOS_AUDIO=null")
        endif()

        # A controller made of SDL's virtual one, up to the core and the screens.
        if(SDL2_FOUND)
            qt_add_executable(gamepad_test tests/gamepad_test.cpp)
            target_link_libraries(gamepad_test PRIVATE
                konsolosretro_ui ${KONSOLOS_UI_PLUGIN}
                konsolosretro_session konsolosretro_core PkgConfig::SDL2
                Qt6::Gui Qt6::Quick Qt6::Qml Qt6::QuickControls2 Qt6::Multimedia Qt6::Test)
            target_compile_definitions(gamepad_test PRIVATE
                KONSOLOS_TEST_CORE="$<TARGET_FILE:konsolos_test_core>")
            add_dependencies(gamepad_test konsolos_test_core)
            add_test(NAME gamepad_test COMMAND gamepad_test)
            set_tests_properties(gamepad_test PROPERTIES
                ENVIRONMENT "QT_QPA_PLATFORM=offscreen;KONSOLOS_AUDIO=null")
        endif()

        # End to end: keyboard navigation through the real QML screens.
        qt_add_executable(ui_test tests/ui_test.cpp)
        target_link_libraries(ui_test PRIVATE
            konsolosretro_ui ${KONSOLOS_UI_PLUGIN}
            konsolosretro_session konsolosretro_core
            Qt6::Gui Qt6::Quick Qt6::Qml Qt6::QuickControls2 Qt6::Multimedia Qt6::Test)
        add_test(NAME ui_test COMMAND ui_test $<TARGET_FILE:konsolos_test_core>)
        set_tests_properties(ui_test PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;KONSOLOS_AUDIO=null")

        # GPU core end to end; skipped with code 77 without OpenGL.
        qt_add_executable(hw_test tests/hw_test.cpp)
        target_link_libraries(hw_test PRIVATE
            konsolosretro_ui ${KONSOLOS_UI_PLUGIN}
            konsolosretro_session konsolosretro_core
            Qt6::Gui Qt6::Quick Qt6::Qml Qt6::QuickControls2 Qt6::Multimedia Qt6::Test)
        add_test(NAME hw_test COMMAND hw_test $<TARGET_FILE:konsolos_hw_test_core>
                                          $<TARGET_FILE:konsolos_test_core>)
        set_tests_properties(hw_test PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;KONSOLOS_AUDIO=null"
            SKIP_RETURN_CODE 77)
    endif()

    add_test(NAME host_test COMMAND host_test $<TARGET_FILE:konsolos_test_core>)
    add_test(NAME audio_test COMMAND audio_test)
    add_test(NAME input_test COMMAND input_test)
    add_test(NAME pacer_test COMMAND pacer_test)
    add_test(NAME rewind_test COMMAND rewind_test)

    # Optional: end-to-end test with the real FCEUmm core.
    set(KONSOLOS_FCEUMM_CORE "" CACHE FILEPATH "FCEUmm core (optional test with a real core)")
    if(KONSOLOS_FCEUMM_CORE)
        add_executable(fceumm_test tests/fceumm_test.cpp)
        target_link_libraries(fceumm_test PRIVATE konsolosretro_core)
        add_test(NAME fceumm_test COMMAND fceumm_test "${KONSOLOS_FCEUMM_CORE}")

        if(TARGET app_test)
            add_test(NAME app_test_fceumm
                     COMMAND app_test "${KONSOLOS_FCEUMM_CORE}" "@nesrom")
            set_tests_properties(app_test_fceumm PROPERTIES
                ENVIRONMENT "QT_QPA_PLATFORM=offscreen;KONSOLOS_AUDIO=null")
        endif()
    endif()
endif()
