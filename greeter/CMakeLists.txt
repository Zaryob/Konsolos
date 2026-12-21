qt_add_executable(konsolos-greeter
    src/main.cpp
)

qt_add_qml_module(konsolos-greeter
    URI Konsolos.Greeter
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    QML_FILES
        qml/Main.qml
    SOURCES
        src/greetdclient.h src/greetdclient.cpp
        src/greeterbackend.h src/greeterbackend.cpp
)

target_include_directories(konsolos-greeter PRIVATE src)

target_link_libraries(konsolos-greeter PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Network
    konsoloscommon konsoloscommonplugin
)

konsolos_add_translations(konsolos-greeter)

install(TARGETS konsolos-greeter RUNTIME DESTINATION bin)
