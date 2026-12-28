# Shared QML module of the greeter, the shell and the retro player: colours,
# status bar, key hints and system info (battery, temperature, RAM, disk, network).
qt_add_library(konsoloscommon STATIC)

# The singleton flag must be known before the module definition.
set_source_files_properties(qml/Common/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(konsoloscommon
    URI Konsolos.Common
    VERSION 1.0
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/Konsolos/Common
    RESOURCE_PREFIX /qt/qml
    QML_FILES
        qml/Common/Theme.qml
        qml/Common/StatusBar.qml
        qml/Common/ConsoleStatusBar.qml
        qml/Common/HintBar.qml
        qml/Common/ConsoleHintBar.qml
        qml/Common/KeyHint.qml
        qml/Common/ConsoleKeyHint.qml
        qml/Common/KStatusBar.qml
        qml/Common/KIcon.qml
        qml/Common/KAppHeader.qml
        qml/Common/KHintBar.qml
        qml/Common/KKeyChip.qml
        qml/Common/KListRow.qml
        qml/Common/KRowFlick.qml
        qml/Common/KField.qml
        qml/Common/KToggle.qml
        qml/Common/KToast.qml
        qml/Common/KActionSheet.qml
        qml/Common/KNotification.qml
        qml/Common/KJobPanel.qml
    SOURCES
        src/systeminfo.h src/systeminfo.cpp
        src/translations.h src/translations.cpp
        src/keytap.h src/keytap.cpp
        src/notifier.h src/notifier.cpp
        src/themecolors.h src/themecolors.cpp
        src/themestore.h src/themestore.cpp
        src/logintheme.h src/logintheme.cpp
        src/packagejob.h src/packagejob.cpp
        src/audiooutputs.h src/audiooutputs.cpp
        src/volumecontrol.h src/volumecontrol.cpp
        src/displaysettings.h src/displaysettings.cpp
    RESOURCES
        fonts/SpaceGrotesk.ttf
        themes/night.json
        themes/amber.json
        themes/phosphor.json
        themes/raspberry.json
        themes/raspberry-light.json
        themes/paper.json
)

target_include_directories(konsoloscommon PUBLIC src)
target_link_libraries(konsoloscommon PUBLIC Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Network)

if(BUILD_TESTING)
    find_package(Qt6 6.8 REQUIRED COMPONENTS Test)
    add_executable(theme_test tests/theme_test.cpp)
    target_link_libraries(theme_test PRIVATE konsoloscommon Qt6::Test)
    target_compile_options(theme_test PRIVATE -Wall -Wextra)
    add_test(NAME theme_test COMMAND theme_test)

    add_executable(packagejob_test tests/packagejob_test.cpp)
    target_link_libraries(packagejob_test PRIVATE konsoloscommon Qt6::Test)
    target_compile_options(packagejob_test PRIVATE -Wall -Wextra)
    add_test(NAME packagejob COMMAND packagejob_test)

    add_executable(volumecontrol_test tests/volumecontrol_test.cpp)
    target_link_libraries(volumecontrol_test PRIVATE konsoloscommon Qt6::Test)
    target_compile_options(volumecontrol_test PRIVATE -Wall -Wextra)
    add_test(NAME volumecontrol COMMAND volumecontrol_test)

    add_executable(displaysettings_test tests/displaysettings_test.cpp)
    target_link_libraries(displaysettings_test PRIVATE konsoloscommon Qt6::Test)
    target_compile_options(displaysettings_test PRIVATE -Wall -Wextra)
    add_test(NAME displaysettings COMMAND displaysettings_test)

    add_executable(audiooutputs_test tests/audiooutputs_test.cpp)
    target_link_libraries(audiooutputs_test PRIVATE konsoloscommon Qt6::Test)
    target_compile_options(audiooutputs_test PRIVATE -Wall -Wextra)
    add_test(NAME audiooutputs COMMAND audiooutputs_test)
endif()
