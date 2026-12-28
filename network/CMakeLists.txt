find_package(Qt6 6.8 REQUIRED COMPONENTS Core DBus Network)

option(KONSOLOS_NETWORK_TESTS "Build the konsolosnet tests and add them to ctest" ON)

add_library(konsolosnet_core STATIC
    src/nmclient.h
    src/nmclient.cpp
    src/nettools.h
    src/nettools.cpp
    src/tailscalestatus.h
    src/tailscalestatus.cpp
    src/bluetooth.h
    src/bluetooth.cpp
    src/networkconfig.h
    src/networkconfig.cpp
    src/hotspot.h
    src/hotspot.cpp
)

set_target_properties(konsolosnet_core PROPERTIES AUTOMOC ON)
target_include_directories(konsolosnet_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(konsolosnet_core PUBLIC Qt6::Core Qt6::DBus Qt6::Network)
target_compile_features(konsolosnet_core PUBLIC cxx_std_20)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(konsolosnet_core PRIVATE -Wall -Wextra)
endif()

# QML module: Konsolos.Network (the back end stays in konsolosnet_core)
find_package(Qt6 6.8 REQUIRED COMPONENTS Qml Quick)

qt_add_library(konsolosnetwork STATIC)

qt_add_qml_module(konsolosnetwork
    URI Konsolos.Network
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/Konsolos/Network
    QML_FILES
        qml/NetworkApp.qml
        qml/QuickNetwork.qml
        qml/WifiPage.qml
        qml/WifiConnectPanel.qml
        qml/KabloPage.qml
        qml/ConnectionPage.qml
        qml/HotspotPage.qml
        qml/BluetoothPage.qml
        qml/BluetoothPairDialog.qml
        qml/BluetoothRow.qml
        qml/BluetoothWatch.qml
        qml/BluetoothDetail.qml
        qml/BluetoothRadar.qml
        qml/BluetoothProblem.qml
        qml/VpnPage.qml
        qml/ToolsPage.qml
        qml/SignalBars.qml
        qml/PingSparkline.qml
        qml/StatTile.qml
    SOURCES
        qml/networkqmltypes.h
        qml/networkqmltypes.cpp
)

set_target_properties(konsolosnetwork PROPERTIES AUTOMOC ON)
# Expose the QML type registration header to the generated typeregistration unit.
target_include_directories(konsolosnetwork PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/qml)
target_link_libraries(konsolosnetwork PUBLIC konsolosnet_core Qt6::Quick Qt6::Qml)
target_link_libraries(konsolosnetwork PRIVATE konsoloscommon konsoloscommonplugin)
target_compile_features(konsolosnetwork PUBLIC cxx_std_20)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(konsolosnetwork PRIVATE -Wall -Wextra)
endif()

if(COMMAND konsolos_add_translations)
    konsolos_add_translations(konsolosnetwork)
endif()

if(KONSOLOS_NETWORK_TESTS)
    enable_testing()

    add_executable(konsolosnet_helpers_test tests/nmhelpers_test.cpp)
    target_link_libraries(konsolosnet_helpers_test PRIVATE konsolosnet_core Qt6::Core)
    target_compile_features(konsolosnet_helpers_test PRIVATE cxx_std_20)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(konsolosnet_helpers_test PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME net_helpers COMMAND konsolosnet_helpers_test)

    add_executable(konsolosnet_config_test tests/networkconfig_test.cpp)
    target_link_libraries(konsolosnet_config_test PRIVATE konsolosnet_core)
    add_test(NAME net_config COMMAND konsolosnet_config_test)

    add_executable(konsolosnet_ping_test tests/ping_test.cpp)
    target_link_libraries(konsolosnet_ping_test PRIVATE konsolosnet_core Qt6::Core)
    target_compile_features(konsolosnet_ping_test PRIVATE cxx_std_20)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(konsolosnet_ping_test PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME net_ping COMMAND konsolosnet_ping_test)

    add_executable(konsolosnet_json_test tests/json_test.cpp)
    target_link_libraries(konsolosnet_json_test PRIVATE konsolosnet_core Qt6::Core)
    target_compile_features(konsolosnet_json_test PRIVATE cxx_std_20)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(konsolosnet_json_test PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME net_json COMMAND konsolosnet_json_test)

    add_executable(konsolosnet_bluetooth_test tests/bluetooth_test.cpp)
    target_link_libraries(konsolosnet_bluetooth_test PRIVATE konsolosnet_core Qt6::Core)
    target_compile_features(konsolosnet_bluetooth_test PRIVATE cxx_std_20)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(konsolosnet_bluetooth_test PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME net_bluetooth COMMAND konsolosnet_bluetooth_test)

    # Talks to a fake NetworkManager, so it needs a bus of its own.
    find_program(DBUS_RUN_SESSION dbus-run-session)
    if(DBUS_RUN_SESSION)
        add_executable(konsolosnet_activation_test tests/nmactivation_test.cpp)
        target_link_libraries(konsolosnet_activation_test PRIVATE konsolosnet_core Qt6::Core)
        target_compile_features(konsolosnet_activation_test PRIVATE cxx_std_20)
        if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
            target_compile_options(konsolosnet_activation_test PRIVATE -Wall -Wextra)
        endif()
        add_test(NAME net_activation
                 COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:konsolosnet_activation_test>)

        add_executable(konsolosnet_hotspot_test tests/hotspot_test.cpp)
        target_link_libraries(konsolosnet_hotspot_test PRIVATE konsolosnet_core Qt6::Core)
        target_compile_features(konsolosnet_hotspot_test PRIVATE cxx_std_20)
        if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
            target_compile_options(konsolosnet_hotspot_test PRIVATE -Wall -Wextra)
        endif()
        add_test(NAME net_hotspot
                 COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:konsolosnet_hotspot_test>)
    endif()
endif()
