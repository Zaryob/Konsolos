find_package(Qt6 REQUIRED COMPONENTS WaylandCompositor DBus)

# libdrm is optional: without it DisplayPower stays at available=false.
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(LIBDRM IMPORTED_TARGET libdrm)
endif()

# The tests are built by default; they can be turned off for a device image.
option(KONSOLOS_SHELL_TESTS "Build the konsolos-shell tests and add them to ctest" ON)
# Only for automatic tests: a fake password check with KONSOLOS_LOCK_FAKE_PASSWORD.
option(KONSOLOS_SHELL_TESTING "Build a fake password check for the lock screen" OFF)

qt_add_executable(konsolos-shell
    src/main.cpp
    src/apps_strings.cpp
    src/inputrouter_logic.h
    src/inputrouter_logic.cpp
    src/logindwatcher.h
    src/logindwatcher.cpp
    src/displaypower.h
    src/displaypower.cpp
    src/notifierbus.h
    src/notifierbus.cpp
)

qt_add_qml_module(konsolos-shell
    URI Konsolos.Shell
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    QML_FILES
        qml/Main.qml
        qml/Home.qml
        qml/HomeTopic.qml
        qml/AppTile.qml
        qml/AppIcon.qml
        qml/QuickSettings.qml
        qml/NavSwitcher.qml
        qml/HeadsetAlert.qml
        qml/LevelRow.qml
        qml/LevelNote.qml
        qml/ScreenSaver.qml
        qml/MediaRow.qml
        qml/LockScreen.qml
    SOURCES
        src/launcher.h src/launcher.cpp
        src/pamauth.h src/pamauth.cpp
        src/inputrouter.h src/inputrouter.cpp
        src/keyboardlink.h src/keyboardlink.cpp
        src/apphost.h src/apphost.cpp
        src/homelayout.h src/homelayout.cpp
        src/releasenotice.h src/releasenotice.cpp
        src/crashnote.h src/crashnote.cpp
)

# The default list of apps, used when no configuration file is found
qt_add_resources(konsolos-shell "konsolosdata"
    PREFIX /konsolos
    BASE data
    FILES data/apps.json
)

target_include_directories(konsolos-shell PRIVATE src)
target_link_libraries(konsolos-shell PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Network Qt6::WaylandCompositor Qt6::DBus
    konsoloscommon konsoloscommonplugin
    konsolosassistant konsolosassistantplugin
)

# Media app ("Kadran") runs in the shell.
if(TARGET konsolosmedia AND TARGET konsolosmediaplugin)
    target_link_libraries(konsolos-shell PRIVATE konsolosmedia konsolosmediaplugin)
    target_compile_definitions(konsolos-shell PRIVATE KONSOLOS_HAVE_MEDIA)
endif()

# "Uygulamalar": built-in and community apps, package install.
if(TARGET konsolosapps AND TARGET konsolosappsplugin)
    target_link_libraries(konsolos-shell PRIVATE konsolosapps konsolosappsplugin)
    target_compile_definitions(konsolos-shell PRIVATE KONSOLOS_HAVE_APPS)
endif()

# GPIO panel ("Pinler"), Linux only.
if(TARGET konsolospins AND TARGET konsolospinsplugin)
    target_link_libraries(konsolos-shell PRIVATE konsolospins konsolospinsplugin)
    target_compile_definitions(konsolos-shell PRIVATE KONSOLOS_HAVE_PINS)
endif()

if(TARGET konsolossettings AND TARGET konsolossettingsplugin)
    target_link_libraries(konsolos-shell PRIVATE konsolossettings konsolossettingsplugin)
    target_compile_definitions(konsolos-shell PRIVATE KONSOLOS_HAVE_SETTINGS)
endif()

# The store; uses the updates page of the System module.
if(TARGET konsolosstore AND TARGET konsolosstoreplugin)
    target_link_libraries(konsolos-shell PRIVATE konsolosstore konsolosstoreplugin)
    target_compile_definitions(konsolos-shell PRIVATE KONSOLOS_HAVE_STORE)
endif()

# Real DPMS is built only when libdrm is found.
if(LIBDRM_FOUND)
    target_link_libraries(konsolos-shell PRIVATE PkgConfig::LIBDRM)
    target_compile_definitions(konsolos-shell PRIVATE KONSOLOS_HAVE_LIBDRM)
endif()

# The System app runs in-process; its module is linked statically and registered
# with Q_IMPORT_QML_PLUGIN.
if(TARGET konsolossysmon AND TARGET konsolossysmonplugin)
    target_link_libraries(konsolos-shell PRIVATE konsolossysmon konsolossysmonplugin)
    target_compile_definitions(konsolos-shell PRIVATE KONSOLOS_HAVE_SYSMON)
endif()

# The SSH app runs in-process too; the shell opens its list and form.
if(TARGET konsolosssh AND TARGET konsolossshplugin)
    target_link_libraries(konsolos-shell PRIVATE konsolosssh konsolossshplugin)
    target_compile_definitions(konsolos-shell PRIVATE KONSOLOS_HAVE_SSH)
endif()

# The Network app runs in-process; Wi-Fi, wired, VPN and tools are in the same module.
if(TARGET konsolosnetwork AND TARGET konsolosnetworkplugin)
    target_link_libraries(konsolos-shell PRIVATE konsolosnetwork konsolosnetworkplugin)
    target_compile_definitions(konsolos-shell PRIVATE KONSOLOS_HAVE_NETWORK)
endif()

# The Files app runs in-process; list, drives and preview are in the same module.
if(TARGET konsolosfiles AND TARGET konsolosfilesplugin)
    target_link_libraries(konsolos-shell PRIVATE konsolosfiles konsolosfilesplugin)
    target_compile_definitions(konsolos-shell PRIVATE KONSOLOS_HAVE_FILES)
endif()

# The Terminal app runs in-process too and is used instead of qterminal.
# If the module is not built, the shell keeps starting the external konsolos-term.
if(TARGET konsolosterm)
    target_link_libraries(konsolos-shell PRIVATE konsolosterm)
    if(TARGET konsolostermplugin)
        target_link_libraries(konsolos-shell PRIVATE konsolostermplugin)
    endif()
    target_compile_definitions(konsolos-shell PRIVATE KONSOLOS_HAVE_TERM)
endif()

# PAM: the lock screen's password check. If it is not found, a fake version that always
# fails is built, so that macOS and development builds work too.
find_library(PAM_LIBRARY pam)
find_path(PAM_INCLUDE_DIR security/pam_appl.h)
if(PAM_LIBRARY AND PAM_INCLUDE_DIR)
    target_compile_definitions(konsolos-shell PRIVATE KONSOLOS_HAVE_PAM)
    target_include_directories(konsolos-shell PRIVATE ${PAM_INCLUDE_DIR})
    target_link_libraries(konsolos-shell PRIVATE ${PAM_LIBRARY})
else()
    message(WARNING "libpam not found: the lock screen's password check will always fail.")
endif()

if(KONSOLOS_SHELL_TESTING)
    target_compile_definitions(konsolos-shell PRIVATE KONSOLOS_SHELL_TESTING)
endif()

konsolos_add_translations(konsolos-shell)

# The names of its own functions in the call stack of a crash.
set_target_properties(konsolos-shell PROPERTIES ENABLE_EXPORTS ON)

install(TARGETS konsolos-shell RUNTIME DESTINATION bin)
install(FILES data/apps.json DESTINATION share/konsolos)

if(KONSOLOS_SHELL_TESTS)
    enable_testing()

    add_executable(shell_inputrouter_test
        tests/inputrouter_test.cpp
        src/inputrouter_logic.cpp
    )
    target_include_directories(shell_inputrouter_test PRIVATE src)
    target_compile_features(shell_inputrouter_test PRIVATE cxx_std_20)
    add_test(NAME shell_inputrouter COMMAND shell_inputrouter_test)

    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(shell_notifier_test
        tests/notifier_test.cpp
        ${CMAKE_SOURCE_DIR}/common/src/notifier.cpp
    )
    target_include_directories(shell_notifier_test PRIVATE ${CMAKE_SOURCE_DIR}/common/src)
    target_link_libraries(shell_notifier_test PRIVATE Qt6::Core Qt6::Qml Qt6::Test)
    add_test(NAME shell_notifier COMMAND shell_notifier_test)
    set_tests_properties(shell_notifier PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    qt_add_executable(shell_releasenotice_test
        tests/releasenotice_test.cpp
        src/releasenotice.h src/releasenotice.cpp
    )
    target_include_directories(shell_releasenotice_test PRIVATE src)
    target_link_libraries(shell_releasenotice_test PRIVATE Qt6::Core Qt6::Qml Qt6::Test)
    add_test(NAME shell_releasenotice COMMAND shell_releasenotice_test)

    qt_add_executable(shell_keyboardlink_test
        tests/keyboardlink_test.cpp
        src/keyboardlink.h src/keyboardlink.cpp
    )
    target_include_directories(shell_keyboardlink_test PRIVATE src)
    target_link_libraries(shell_keyboardlink_test PRIVATE Qt6::Core Qt6::Qml Qt6::Test)
    target_compile_definitions(shell_keyboardlink_test PRIVATE
        KONSOLOS_LINK="${CMAKE_SOURCE_DIR}/system/keyboard/konsolos_link.py"
        KONSOLOS_LINK_TEST="${CMAKE_SOURCE_DIR}/shell/tests/konsolos_link_test.py")
    add_test(NAME shell_keyboardlink COMMAND shell_keyboardlink_test)

    add_test(NAME system_session COMMAND sh ${CMAKE_SOURCE_DIR}/system/tests/session_test.sh
        ${CMAKE_SOURCE_DIR}/system/bin/konsolos-session)

    find_package(Python3 COMPONENTS Interpreter)
    if(Python3_Interpreter_FOUND)
        add_test(NAME system_keyboard COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/system/tests/keyboard_test.py
            ${CMAKE_SOURCE_DIR}/system/bin/konsolos-keyboard)
    endif()

    qt_add_executable(shell_homelayout_test
        tests/homelayout_test.cpp
        src/homelayout.h src/homelayout.cpp
    )
    target_include_directories(shell_homelayout_test PRIVATE src)
    target_link_libraries(shell_homelayout_test PRIVATE Qt6::Core Qt6::Qml Qt6::Test)
    add_test(NAME shell_homelayout COMMAND shell_homelayout_test)

    qt_add_executable(shell_translations_test
        tests/translations_test.cpp
        ${CMAKE_SOURCE_DIR}/common/src/translations.cpp
    )
    target_include_directories(shell_translations_test PRIVATE ${CMAKE_SOURCE_DIR}/common/src)
    target_link_libraries(shell_translations_test PRIVATE Qt6::Core Qt6::Test)
    konsolos_add_translations(shell_translations_test)
    add_test(NAME shell_translations COMMAND shell_translations_test)
endif()
