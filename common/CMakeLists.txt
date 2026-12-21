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
        qml/Common/KField.qml
        qml/Common/KToggle.qml
        qml/Common/KToast.qml
        qml/Common/KActionSheet.qml
        qml/Common/KNotification.qml
    SOURCES
        src/systeminfo.h src/systeminfo.cpp
        src/translations.h src/translations.cpp
        src/keytap.h src/keytap.cpp
        src/notifier.h src/notifier.cpp
)

target_include_directories(konsoloscommon PUBLIC src)
target_link_libraries(konsoloscommon PUBLIC Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Network)
