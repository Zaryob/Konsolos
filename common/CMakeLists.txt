# Giriş ekranı, kabuk ve retro oyuncusunun paylaştığı QML modülü: renkler,
# durum çubuğu, tuş ipucu çubuğu ve sistem bilgisi (pil, sıcaklık, RAM, disk, ağ).
qt_add_library(pt35common STATIC)

# Tekil (singleton) bilgisi modül tanımından önce verilmeli.
set_source_files_properties(qml/PT35/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(pt35common
    URI PT35
    VERSION 1.0
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/PT35
    RESOURCE_PREFIX /qt/qml
    QML_FILES
        qml/PT35/Theme.qml
        qml/PT35/StatusBar.qml
        qml/PT35/ConsoleStatusBar.qml
        qml/PT35/HintBar.qml
        qml/PT35/ConsoleHintBar.qml
        qml/PT35/KeyHint.qml
        qml/PT35/ConsoleKeyHint.qml
    SOURCES
        src/systeminfo.h src/systeminfo.cpp
        src/translations.h src/translations.cpp
)

target_include_directories(pt35common PUBLIC src)
target_link_libraries(pt35common PUBLIC Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Network)
