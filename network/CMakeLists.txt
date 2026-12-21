find_package(Qt6 6.4 REQUIRED COMPONENTS Core DBus Network)

option(KONSOLOS_NETWORK_TESTS "pt35net testlerini derle ve ctest'e ekle" ON)

add_library(pt35net_core STATIC
    src/nmclient.h
    src/nmclient.cpp
    src/nettools.h
    src/nettools.cpp
    src/tailscalestatus.h
    src/tailscalestatus.cpp
    src/bluetooth.h
    src/bluetooth.cpp
)

set_target_properties(pt35net_core PROPERTIES AUTOMOC ON)
target_include_directories(pt35net_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(pt35net_core PUBLIC Qt6::Core Qt6::DBus Qt6::Network)
target_compile_features(pt35net_core PUBLIC cxx_std_20)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(pt35net_core PRIVATE -Wall -Wextra)
endif()

# QML modülü: Konsolos.Network (arka uç pt35net_core'da kalır)
find_package(Qt6 6.4 REQUIRED COMPONENTS Qml Quick)

qt_add_library(pt35network STATIC)

qt_add_qml_module(pt35network
    URI Konsolos.Network
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/Konsolos/Network
    QML_FILES
        qml/NetworkApp.qml
        qml/WifiPage.qml
        qml/WifiConnectPanel.qml
        qml/KabloPage.qml
        qml/BluetoothPage.qml
        qml/BluetoothPairDialog.qml
        qml/VpnPage.qml
        qml/ToolsPage.qml
        qml/SignalBars.qml
        qml/PingSparkline.qml
        qml/StatTile.qml
    SOURCES
        qml/networkqmltypes.h
        qml/networkqmltypes.cpp
)

set_target_properties(pt35network PROPERTIES AUTOMOC ON)
# Expose the QML type registration header to the generated typeregistration unit.
target_include_directories(pt35network PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/qml)
target_link_libraries(pt35network PUBLIC pt35net_core Qt6::Quick Qt6::Qml)
target_link_libraries(pt35network PRIVATE pt35common pt35commonplugin)
target_compile_features(pt35network PUBLIC cxx_std_20)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(pt35network PRIVATE -Wall -Wextra)
endif()

if(COMMAND konsolos_add_translations)
    konsolos_add_translations(pt35network)
endif()

if(KONSOLOS_NETWORK_TESTS)
    enable_testing()

    add_executable(pt35net_helpers_test tests/nmhelpers_test.cpp)
    target_link_libraries(pt35net_helpers_test PRIVATE pt35net_core Qt6::Core)
    target_compile_features(pt35net_helpers_test PRIVATE cxx_std_20)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(pt35net_helpers_test PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME net_helpers COMMAND pt35net_helpers_test)

    add_executable(pt35net_ping_test tests/ping_test.cpp)
    target_link_libraries(pt35net_ping_test PRIVATE pt35net_core Qt6::Core)
    target_compile_features(pt35net_ping_test PRIVATE cxx_std_20)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(pt35net_ping_test PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME net_ping COMMAND pt35net_ping_test)

    add_executable(pt35net_json_test tests/json_test.cpp)
    target_link_libraries(pt35net_json_test PRIVATE pt35net_core Qt6::Core)
    target_compile_features(pt35net_json_test PRIVATE cxx_std_20)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(pt35net_json_test PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME net_json COMMAND pt35net_json_test)

    add_executable(pt35net_bluetooth_test tests/bluetooth_test.cpp)
    target_link_libraries(pt35net_bluetooth_test PRIVATE pt35net_core Qt6::Core)
    target_compile_features(pt35net_bluetooth_test PRIVATE cxx_std_20)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(pt35net_bluetooth_test PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME net_bluetooth COMMAND pt35net_bluetooth_test)
endif()
