# Settings: themes, screen and sound. Runs in the shell.
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Qml Quick)

qt_add_library(konsolossettings STATIC)

qt_add_qml_module(konsolossettings
    URI Konsolos.Settings
    VERSION 1.0
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/Konsolos/Settings
    RESOURCE_PREFIX /qt/qml
    QML_FILES
        qml/SettingsApp.qml
        qml/SettingList.qml
        qml/ScreenPage.qml
        qml/SoundPage.qml
        qml/ThemePage.qml
        qml/ThemeCard.qml
)

target_link_libraries(konsolossettings PUBLIC Qt6::Core Qt6::Qml Qt6::Quick konsoloscommon konsoloscommonplugin)

konsolos_add_translations(konsolossettings)
