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

# Qt katmanı: oturum, tuş eşleme, görünüm ve sekme modeli.
find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Qml Quick Test)

qt_add_library(pt35term STATIC)

qt_add_qml_module(pt35term
    URI Konsolos.Terminal
    VERSION 1.0
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/Konsolos/Terminal
    RESOURCE_PREFIX /qt/qml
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

target_link_libraries(pt35term PUBLIC pt35term_core Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick)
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

if(PT35_TERM_BUILD_TESTS)
    file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/test_home)

    add_executable(session_test tests/session_test.cpp)
    target_link_libraries(session_test PRIVATE pt35term Qt6::Test)
    target_compile_options(session_test PRIVATE -Wall -Wextra)
    add_test(NAME session_test COMMAND session_test)
    set_tests_properties(session_test PROPERTIES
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

endif()

# Görünüm ve uygulama: sonraki adımda
