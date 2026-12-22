# Konsolos.UI: the component kit community apps are written with. It brings
# Konsolos.Common along (Theme, KListRow, KHintBar…) and the KApp object.
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Qml Quick QuickControls2)

qt_add_library(konsolosui STATIC)

qt_add_qml_module(konsolosui
    URI Konsolos.UI
    VERSION 1.0
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/Konsolos/UI
    RESOURCE_PREFIX /qt/qml
    IMPORTS Konsolos.Common
    QML_FILES
        qml/KApplication.qml
        qml/KTabs.qml
        qml/KPage.qml
        qml/KButton.qml
        qml/KCard.qml
        qml/KChoice.qml
        qml/KSlider.qml
        qml/KDialog.qml
    SOURCES
        src/kapp.h src/kapp.cpp
)

target_include_directories(konsolosui PUBLIC src)
target_link_libraries(konsolosui PUBLIC Qt6::Core Qt6::Qml Qt6::Quick Qt6::QuickControls2
                      konsoloscommon konsoloscommonplugin)
target_compile_options(konsolosui PRIVATE -Wall -Wextra)

find_package(Qt6 QUIET COMPONENTS DBus)
if(TARGET Qt6::DBus)
    target_link_libraries(konsolosui PUBLIC Qt6::DBus)
    target_compile_definitions(konsolosui PRIVATE KONSOLOS_HAVE_DBUS)
endif()

konsolos_add_translations(konsolosui)
