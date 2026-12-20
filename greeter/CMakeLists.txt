qt_add_executable(pt35-greeter
    src/main.cpp
)

qt_add_qml_module(pt35-greeter
    URI PT35.Greeter
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    QML_FILES
        qml/Main.qml
    SOURCES
        src/greetdclient.h src/greetdclient.cpp
        src/greeterbackend.h src/greeterbackend.cpp
)

target_include_directories(pt35-greeter PRIVATE src)

target_link_libraries(pt35-greeter PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Network
    pt35common pt35commonplugin
)

konsolos_add_translations(pt35-greeter)

install(TARGETS pt35-greeter RUNTIME DESTINATION bin)
