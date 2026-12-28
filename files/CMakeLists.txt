find_package(Qt6 6.8 REQUIRED COMPONENTS Core DBus Network)

option(KONSOLOS_FILES_TESTS "Build the konsolosfiles tests and add them to ctest" ON)

add_library(konsolosfiles_core STATIC
    src/dirmodel.h
    src/dirmodel.cpp
    src/fileops.h
    src/fileops.cpp
    src/drives.h
    src/drives.cpp
    src/netmounts.h
    src/netmounts.cpp
    src/smbshares.h
    src/smbshares.cpp
    src/preview.h
    src/preview.cpp
    src/places.h
    src/places.cpp
)

set_target_properties(konsolosfiles_core PROPERTIES AUTOMOC ON)
target_include_directories(konsolosfiles_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/../common/src)
target_link_libraries(konsolosfiles_core PUBLIC Qt6::Core Qt6::DBus Qt6::Network konsolosssh_core)
target_compile_features(konsolosfiles_core PUBLIC cxx_std_20)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(konsolosfiles_core PRIVATE -Wall -Wextra)
endif()

# QML module: Konsolos.Files (the back end stays in konsolosfiles_core)
find_package(Qt6 6.8 REQUIRED COMPONENTS Qml Quick)

qt_add_library(konsolosfiles STATIC)

qt_add_qml_module(konsolosfiles
    URI Konsolos.Files
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/Konsolos/Files
    QML_FILES
        qml/FilesApp.qml
        qml/FilesOpsPanel.qml
        qml/ImageViewer.qml
        qml/ShareForm.qml
    SOURCES
        qml/filesqmltypes.h
        qml/filesqmltypes.cpp
)

set_target_properties(konsolosfiles PROPERTIES AUTOMOC ON)
target_include_directories(konsolosfiles PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/qml)
target_link_libraries(konsolosfiles PUBLIC konsolosfiles_core Qt6::Quick Qt6::Qml)
target_link_libraries(konsolosfiles PRIVATE konsoloscommon konsoloscommonplugin)
target_compile_features(konsolosfiles PUBLIC cxx_std_20)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(konsolosfiles PRIVATE -Wall -Wextra)
endif()

if(COMMAND konsolos_add_translations)
    konsolos_add_translations(konsolosfiles)
endif()

if(KONSOLOS_FILES_TESTS)
    enable_testing()
    find_package(Qt6 6.8 REQUIRED COMPONENTS Test)

    function(konsolosfiles_add_test name source)
        add_executable(konsolosfiles_${name}_test ${source})
        target_link_libraries(konsolosfiles_${name}_test PRIVATE konsolosfiles_core Qt6::Core Qt6::Test)
        target_compile_features(konsolosfiles_${name}_test PRIVATE cxx_std_20)
        if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
            target_compile_options(konsolosfiles_${name}_test PRIVATE -Wall -Wextra)
        endif()
        add_test(NAME files_${name} COMMAND konsolosfiles_${name}_test)
    endfunction()

    konsolosfiles_add_test(text tests/tst_text.cpp)
    konsolosfiles_add_test(git tests/tst_git.cpp)
    konsolosfiles_add_test(dirmodel tests/tst_dirmodel.cpp)
    konsolosfiles_add_test(fileops tests/tst_fileops.cpp)
    konsolosfiles_add_test(netmounts tests/tst_netmounts.cpp)
endif()
