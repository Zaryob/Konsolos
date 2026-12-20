# Terminal çekirdeği: libvterm tabanlı öykünücü, pty ve ssh_config (Qt'siz).
find_package(PkgConfig REQUIRED)
pkg_check_modules(VTERM REQUIRED IMPORTED_TARGET vterm)

add_library(pt35term_core STATIC
    src/ptyprocess.cpp
    src/ptyprocess.h
    src/vtscreen.cpp
    src/vtscreen.h
    src/sshconfig.cpp
    src/sshconfig.h
)

target_include_directories(pt35term_core PUBLIC src)
target_link_libraries(pt35term_core PUBLIC PkgConfig::VTERM)
target_compile_features(pt35term_core PUBLIC cxx_std_17)
target_compile_options(pt35term_core PRIVATE -Wall -Wextra)
set_target_properties(pt35term_core PROPERTIES POSITION_INDEPENDENT_CODE ON)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_libraries(pt35term_core PUBLIC util)
endif()

option(PT35_TERM_BUILD_TESTS "Terminal çekirdek testlerini derle" ON)

if(PT35_TERM_BUILD_TESTS)
    add_executable(vtscreen_test tests/vtscreen_test.cpp)
    target_link_libraries(vtscreen_test PRIVATE pt35term_core)
    target_compile_options(vtscreen_test PRIVATE -Wall -Wextra)
    add_test(NAME vtscreen_test COMMAND vtscreen_test)

    add_executable(sshconfig_test tests/sshconfig_test.cpp)
    target_link_libraries(sshconfig_test PRIVATE pt35term_core)
    target_compile_options(sshconfig_test PRIVATE -Wall -Wextra)
    add_test(NAME sshconfig_test COMMAND sshconfig_test)
endif()

# Qt katmanı: oturum, tuş eşleme, görünüm, sekme modeli ve QML ekranları.
find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Qml Quick Test)

# Qt 6.8+: alt dizinlerdeki QML dosyaları için de qmldir üretilsin (QTP0004).
if(QT_KNOWN_POLICY_QTP0004)
    qt_policy(SET QTP0004 NEW)
endif()

qt_add_library(pt35term STATIC)

qt_add_qml_module(pt35term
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
        src/terminalview.h
        src/terminalview.cpp
        src/terminaltabs.h
        src/terminaltabs.cpp
)

target_link_libraries(pt35term PUBLIC
    pt35term_core
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    pt35common
    pt35commonplugin
)
target_include_directories(pt35term PUBLIC src)
target_compile_features(pt35term PUBLIC cxx_std_17)
target_compile_options(pt35term PRIVATE -Wall -Wextra)
set_target_properties(pt35term PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Statik kitaplıkta QML eklentisi ayrı hedef olur; çalıştırmalar onu da bağlar.
set(PT35_TERM_PLUGIN "")
if(TARGET pt35termplugin)
    get_target_property(PT35_TERM_PLUGIN_TYPE pt35termplugin TYPE)
    if(PT35_TERM_PLUGIN_TYPE STREQUAL "STATIC_LIBRARY")
        set(PT35_TERM_PLUGIN pt35termplugin)
    endif()
endif()

# macOS ld: statik QML eklentisi ile kitaplık iki kez bağlanır; zararsız uyarıyı sustur.
if(APPLE)
    set(PT35_TERM_LINK_OPTIONS "LINKER:-no_warn_duplicate_libraries")
else()
    set(PT35_TERM_LINK_OPTIONS "")
endif()

# Geliştirici koşucusu; kurulmaz.
qt_add_executable(pt35-term-dev dev/main.cpp)
qt_add_qml_module(pt35-term-dev
    URI Konsolos.TerminalDev
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    QML_FILES
        dev/DevMain.qml
)
target_link_libraries(pt35-term-dev PRIVATE
    pt35term
    ${PT35_TERM_PLUGIN}
    pt35common
    pt35commonplugin
    Qt6::Quick
    Qt6::Qml
)
target_compile_options(pt35-term-dev PRIVATE -Wall -Wextra)
target_link_options(pt35-term-dev PRIVATE ${PT35_TERM_LINK_OPTIONS})
if(PT35_TERM_PLUGIN)
    target_compile_definitions(pt35-term-dev PRIVATE PT35_TERM_STATIC_PLUGINS)
endif()

if(PT35_TERM_BUILD_TESTS)
    file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/test_home)

    add_executable(term_session_test tests/session_test.cpp)
    target_link_libraries(term_session_test PRIVATE pt35term Qt6::Test)
    target_compile_options(term_session_test PRIVATE -Wall -Wextra)
    add_test(NAME term_session_test COMMAND term_session_test)
    set_tests_properties(term_session_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;HOME=${CMAKE_CURRENT_BINARY_DIR}/test_home")

    add_executable(view_test tests/view_test.cpp)
    target_link_libraries(view_test PRIVATE pt35term Qt6::Quick Qt6::Test)
    target_compile_options(view_test PRIVATE -Wall -Wextra)
    add_test(NAME view_test COMMAND view_test)
    set_tests_properties(view_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;HOME=${CMAKE_CURRENT_BINARY_DIR}/test_home")

    add_executable(settings_test tests/settings_test.cpp)
    target_link_libraries(settings_test PRIVATE pt35term Qt6::Test)
    target_compile_options(settings_test PRIVATE -Wall -Wextra)
    add_test(NAME settings_test COMMAND settings_test)
    set_tests_properties(settings_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;HOME=${CMAKE_CURRENT_BINARY_DIR}/test_home;KONSOLOS_CONFIG=${CMAKE_CURRENT_BINARY_DIR}/test_home/konsolos.conf")

    add_executable(term_ui_test tests/ui_test.cpp)
    target_link_libraries(term_ui_test PRIVATE
        pt35term
        ${PT35_TERM_PLUGIN}
        pt35common
        pt35commonplugin
        Qt6::Quick
        Qt6::Qml
        Qt6::Test
    )
    target_compile_options(term_ui_test PRIVATE -Wall -Wextra)
    target_link_options(term_ui_test PRIVATE ${PT35_TERM_LINK_OPTIONS})
    if(PT35_TERM_PLUGIN)
        target_compile_definitions(term_ui_test PRIVATE PT35_TERM_STATIC_PLUGINS)
    endif()
    add_test(NAME term_ui_test COMMAND term_ui_test)
    set_tests_properties(term_ui_test PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;HOME=${CMAKE_CURRENT_BINARY_DIR}/test_home")
endif()
