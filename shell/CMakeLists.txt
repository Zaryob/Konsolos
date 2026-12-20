find_package(Qt6 REQUIRED COMPONENTS WaylandCompositor)

qt_add_executable(pt35-shell
    src/main.cpp
    src/apps_strings.cpp
)

qt_add_qml_module(pt35-shell
    URI PT35.Shell
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    QML_FILES
        qml/Main.qml
        qml/Home.qml
        qml/AppTile.qml
        qml/AppIcon.qml
        qml/QuickSettings.qml
        qml/Toast.qml
    SOURCES
        src/launcher.h src/launcher.cpp
)

# Yapılandırma dosyası bulunamazsa kullanılacak varsayılan uygulama listesi
qt_add_resources(pt35-shell "pt35data"
    PREFIX /pt35
    BASE data
    FILES data/apps.json
)

target_include_directories(pt35-shell PRIVATE src)
target_link_libraries(pt35-shell PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Network Qt6::WaylandCompositor
    pt35common pt35commonplugin
)

konsolos_add_translations(pt35-shell)

install(TARGETS pt35-shell RUNTIME DESTINATION bin)
install(FILES data/apps.json DESTINATION share/pt35)
