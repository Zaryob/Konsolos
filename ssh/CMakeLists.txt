find_package(Qt6 6.8 REQUIRED COMPONENTS Core Network Qml Quick)

option(KONSOLOS_SSH_TESTS "konsolosssh_core testlerini derle ve ctest'e ekle" ON)

add_library(konsolosssh_core STATIC
    src/sshconfigfile.h
    src/sshconfigfile.cpp
    src/serverstore.h
    src/serverstore.cpp
    src/reachability.h
    src/reachability.cpp
    src/sshtools.h
    src/sshtools.cpp
    src/hostkeycheck.h
    src/hostkeycheck.cpp
)

set_target_properties(konsolosssh_core PROPERTIES AUTOMOC ON)
target_include_directories(konsolosssh_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(konsolosssh_core PUBLIC Qt6::Core Qt6::Network)
target_compile_features(konsolosssh_core PUBLIC cxx_std_20)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(konsolosssh_core PRIVATE -Wall -Wextra)
endif()

# QML module: Konsolos.Ssh (list + form). The back end stays in konsolosssh_core.
qt_add_library(konsolosssh STATIC)

qt_add_qml_module(konsolosssh
    URI Konsolos.Ssh
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/Konsolos/Ssh
    QML_FILES
        qml/SshApp.qml
        qml/ServerList.qml
        qml/ServerForm.qml
        qml/FormField.qml
        qml/HostKeyDialog.qml
    SOURCES
        qml/serverlistmodel.h
        qml/serverlistmodel.cpp
        qml/sshqmltypes.h
        qml/sshqmltypes.cpp
)

set_target_properties(konsolosssh PROPERTIES AUTOMOC ON)
# Makes the header visible to the unit generated for the QML types.
target_include_directories(konsolosssh PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/qml)
target_link_libraries(konsolosssh PUBLIC konsolosssh_core Qt6::Quick Qt6::Qml)
target_link_libraries(konsolosssh PRIVATE konsoloscommon konsoloscommonplugin)
target_compile_features(konsolosssh PUBLIC cxx_std_20)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(konsolosssh PRIVATE -Wall -Wextra)
endif()

if(COMMAND konsolos_add_translations)
    konsolos_add_translations(konsolosssh)
endif()

if(KONSOLOS_SSH_TESTS)
    enable_testing()

    set(KONSOLOS_SSH_TEST_SOURCES
        sshconfigfile
        serverstore
        reachability
        sshtools
        hostkeycheck
    )

    foreach(name IN LISTS KONSOLOS_SSH_TEST_SOURCES)
        add_executable(konsolosssh_${name}_test tests/${name}_test.cpp)
        target_link_libraries(konsolosssh_${name}_test PRIVATE konsolosssh_core Qt6::Core Qt6::Network)
        target_compile_features(konsolosssh_${name}_test PRIVATE cxx_std_20)
        if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
            target_compile_options(konsolosssh_${name}_test PRIVATE -Wall -Wextra)
        endif()
        add_test(NAME ssh_${name} COMMAND konsolosssh_${name}_test)
    endforeach()
endif()
