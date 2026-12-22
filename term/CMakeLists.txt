# Terminal core: an emulator based on libvterm, pty and ssh_config (without Qt).
find_package(PkgConfig REQUIRED)
pkg_check_modules(VTERM REQUIRED IMPORTED_TARGET vterm)

add_library(konsolosterm_core STATIC
    src/ptyprocess.cpp
    src/ptyprocess.h
    src/vtscreen.cpp
    src/vtscreen.h
    src/sshconfig.cpp
    src/sshconfig.h
)

target_include_directories(konsolosterm_core PUBLIC src)
target_link_libraries(konsolosterm_core PUBLIC PkgConfig::VTERM)
target_compile_features(konsolosterm_core PUBLIC cxx_std_17)
target_compile_options(konsolosterm_core PRIVATE -Wall -Wextra)
set_target_properties(konsolosterm_core PROPERTIES POSITION_INDEPENDENT_CODE ON)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_libraries(konsolosterm_core PUBLIC util)
endif()

option(KONSOLOS_TERM_BUILD_TESTS "Build the terminal core tests" ON)

if(KONSOLOS_TERM_BUILD_TESTS)
    add_executable(vtscreen_test tests/vtscreen_test.cpp)
    target_link_libraries(vtscreen_test PRIVATE konsolosterm_core)
    target_compile_options(vtscreen_test PRIVATE -Wall -Wextra)
    add_test(NAME vtscreen_test COMMAND vtscreen_test)

    add_executable(sshconfig_test tests/sshconfig_test.cpp)
    target_link_libraries(sshconfig_test PRIVATE konsolosterm_core)
    target_compile_options(sshconfig_test PRIVATE -Wall -Wextra)
    add_test(NAME sshconfig_test COMMAND sshconfig_test)
endif()

# Qt layer: session, key mapping, view, tab model and the QML screens.
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Qml Quick Network Test)

# Qt 6.8+: generate a qmldir for the QML files in subfolders too (QTP0004).
if(QT_KNOWN_POLICY_QTP0004)
    qt_policy(SET QTP0004 NEW)
endif()

qt_add_library(konsolosterm STATIC)

qt_add_qml_module(konsolosterm
    URI Konsolos.Terminal
    VERSION 1.0
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/Konsolos/Terminal
    RESOURCE_PREFIX /qt/qml
    QML_FILES
        qml/TerminalApp.qml
        qml/TerminalTabBar.qml
        qml/TerminalStatusLine.qml
        qml/TerminalKeyBar.qml
        qml/AppearancePanel.qml
        qml/BarButton.qml
        qml/ChoiceButton.qml
        qml/ThemeSwatch.qml
        qml/LockBadge.qml
    SOURCES
        src/boxdraw.h
        src/boxdraw.cpp
        src/keymap.h
        src/keymap.cpp
        src/terminalthemes.h
        src/terminalthemes.cpp
        src/terminalsettings.h
        src/terminalsettings.cpp
        src/terminalsession.h
        src/terminalsession.cpp
        src/sshsessioninfo.h
        src/sshsessioninfo.cpp
        src/terminalview.h
        src/terminalview.cpp
        src/terminaltabs.h
        src/terminaltabs.cpp
)

target_link_libraries(konsolosterm PUBLIC
    konsolosterm_core
    konsoloscommon
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::Network
    konsoloscommon
    konsoloscommonplugin
)
target_include_directories(konsolosterm PUBLIC src ../common/src)
target_compile_features(konsolosterm PUBLIC cxx_std_17)
target_compile_options(konsolosterm PRIVATE -Wall -Wextra)
set_target_properties(konsolosterm PROPERTIES POSITION_INDEPENDENT_CODE ON)

# In a static library the QML plugin is a separate target; executables link it as well.
set(KONSOLOS_TERM_PLUGIN "")
if(TARGET konsolostermplugin)
    get_target_property(KONSOLOS_TERM_PLUGIN_TYPE konsolostermplugin TYPE)
    if(KONSOLOS_TERM_PLUGIN_TYPE STREQUAL "STATIC_LIBRARY")
        set(KONSOLOS_TERM_PLUGIN konsolostermplugin)
    endif()
endif()

# macOS ld: a static QML plugin and its library are linked twice; silence the harmless warning.
if(APPLE)
    set(KONSOLOS_TERM_LINK_OPTIONS "LINKER:-no_warn_duplicate_libraries")
else()
    set(KONSOLOS_TERM_LINK_OPTIONS "")
endif()

# The developer runner; not installed.
qt_add_executable(konsolos-term-dev dev/main.cpp)
qt_add_qml_module(konsolos-term-dev
    URI Konsolos.TerminalDev
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    QML_FILES
        dev/DevMain.qml
)
target_link_libraries(konsolos-term-dev PRIVATE
    konsolosterm
    ${KONSOLOS_TERM_PLUGIN}
    konsoloscommon
    konsoloscommonplugin
    Qt6::Quick
    Qt6::Qml
)
target_compile_options(konsolos-term-dev PRIVATE -Wall -Wextra)
target_link_options(konsolos-term-dev PRIVATE ${KONSOLOS_TERM_LINK_OPTIONS})
if(KONSOLOS_TERM_PLUGIN)
    target_compile_definitions(konsolos-term-dev PRIVATE KONSOLOS_TERM_STATIC_PLUGINS)
endif()

if(KONSOLOS_TERM_BUILD_TESTS)
    file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/test_home)

    add_executable(term_session_test tests/session_test.cpp)
    target_link_libraries(term_session_test PRIVATE konsolosterm Qt6::Test)
    target_compile_options(term_session_test PRIVATE -Wall -Wextra)
    add_test(NAME term_session_test COMMAND term_session_test)
    set_tests_properties(term_session_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;HOME=${CMAKE_CURRENT_BINARY_DIR}/test_home")

    add_executable(view_test tests/view_test.cpp)
    target_link_libraries(view_test PRIVATE konsolosterm Qt6::Quick Qt6::Test)
    target_compile_options(view_test PRIVATE -Wall -Wextra)
    add_test(NAME view_test COMMAND view_test)
    set_tests_properties(view_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;HOME=${CMAKE_CURRENT_BINARY_DIR}/test_home")

    add_executable(settings_test tests/settings_test.cpp)
    target_link_libraries(settings_test PRIVATE konsolosterm Qt6::Test)
    target_compile_options(settings_test PRIVATE -Wall -Wextra)
    add_test(NAME settings_test COMMAND settings_test)
    set_tests_properties(settings_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;HOME=${CMAKE_CURRENT_BINARY_DIR}/test_home;KONSOLOS_CONFIG=${CMAKE_CURRENT_BINARY_DIR}/test_home/konsolos.conf")

    add_executable(term_ui_test tests/ui_test.cpp)
    target_link_libraries(term_ui_test PRIVATE
        konsolosterm
        ${KONSOLOS_TERM_PLUGIN}
        konsoloscommon
        konsoloscommonplugin
        Qt6::Quick
        Qt6::Qml
        Qt6::Test
    )
    target_compile_options(term_ui_test PRIVATE -Wall -Wextra)
    target_link_options(term_ui_test PRIVATE ${KONSOLOS_TERM_LINK_OPTIONS})
    if(KONSOLOS_TERM_PLUGIN)
        target_compile_definitions(term_ui_test PRIVATE KONSOLOS_TERM_STATIC_PLUGINS)
    endif()
    add_test(NAME term_ui_test COMMAND term_ui_test)
    set_tests_properties(term_ui_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;HOME=${CMAKE_CURRENT_BINARY_DIR}/test_home")
endif()
