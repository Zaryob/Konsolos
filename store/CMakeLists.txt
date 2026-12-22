# The store: Debian's apps and packages, runs in the shell.
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Concurrent Qml Quick Test)
# The app catalogue of Debian. Without it only the picks and the search are left.
find_package(AppStreamQt 1.0 QUIET)

qt_add_library(konsolosstore STATIC)

qt_add_qml_module(konsolosstore
    URI Konsolos.Store
    VERSION 1.0
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/Konsolos/Store
    RESOURCE_PREFIX /qt/qml
    QML_FILES
        qml/StoreApp.qml
        qml/StoreRow.qml
        qml/DetailPage.qml
    SOURCES
        src/storedata.h src/storedata.cpp
        src/storecatalog.h src/storecatalog.cpp
        src/storetiles.h src/storetiles.cpp
)

qt_add_resources(konsolosstore store_data
    PREFIX /store
    BASE data
    FILES data/picks.json
)

target_include_directories(konsolosstore PUBLIC src)
target_link_libraries(konsolosstore PUBLIC
    Qt6::Core Qt6::Concurrent Qt6::Qml Qt6::Quick
    konsoloscommon konsoloscommonplugin
    konsolossysmon konsolossysmonplugin
)
target_compile_options(konsolosstore PRIVATE -Wall -Wextra)
if(AppStreamQt_FOUND)
    target_link_libraries(konsolosstore PRIVATE AppStreamQt)
    target_compile_definitions(konsolosstore PRIVATE KONSOLOS_HAVE_APPSTREAM)
else()
    message(STATUS "AppStreamQt not found: the store shows only its picks and the search")
endif()

konsolos_add_translations(konsolosstore)

if(BUILD_TESTING)
    qt_add_executable(store_test
        tests/tst_store.cpp
        src/storedata.cpp
    )
    target_include_directories(store_test PRIVATE src)
    target_link_libraries(store_test PRIVATE Qt6::Core Qt6::Test)
    target_compile_options(store_test PRIVATE -Wall -Wextra)
    target_compile_definitions(store_test PRIVATE STORE_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
    add_test(NAME store COMMAND store_test)
endif()
