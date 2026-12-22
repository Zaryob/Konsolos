# App framework, stage 1: manifest and package handling, the permission
# gates, the "Uygulamalar" screen of the shell and konsolos-app-runner.
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Network Qml Quick Test)

add_library(konsolosappscore STATIC
    src/manifest.h src/manifest.cpp
    src/package.h src/package.cpp
    src/gates.h src/gates.cpp
)
target_include_directories(konsolosappscore PUBLIC src)
target_link_libraries(konsolosappscore PUBLIC Qt6::Core Qt6::Network Qt6::Qml)
target_compile_options(konsolosappscore PRIVATE -Wall -Wextra)
set_target_properties(konsolosappscore PROPERTIES AUTOMOC ON)

# The shell's in-process app.
qt_add_library(konsolosapps STATIC)
qt_add_qml_module(konsolosapps
    URI Konsolos.Apps
    VERSION 1.0
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/Konsolos/Apps
    RESOURCE_PREFIX /qt/qml
    QML_FILES
        qml/AppsApp.qml
        qml/InstallSheet.qml
    SOURCES
        src/appregistry.h src/appregistry.cpp
)
target_link_libraries(konsolosapps PUBLIC konsolosappscore Qt6::Quick konsoloscommon konsoloscommonplugin)
target_compile_options(konsolosapps PRIVATE -Wall -Wextra)
konsolos_add_translations(konsolosapps)

# Runs one community app in its own process.
qt_add_executable(konsolos-app-runner runner/main.cpp)
target_link_libraries(konsolos-app-runner PRIVATE konsolosappscore konsolosui konsolosuiplugin
                      konsoloscommon konsoloscommonplugin Qt6::Quick)
konsolos_add_translations(konsolos-app-runner)
install(TARGETS konsolos-app-runner RUNTIME DESTINATION bin)

option(KONSOLOS_APPS_TESTS "Uygulama çatısı testlerini derle" ON)
if(KONSOLOS_APPS_TESTS)
    enable_testing()
    qt_add_executable(apps_test tests/tst_apps.cpp src/appregistry.cpp)
    target_include_directories(apps_test PRIVATE src)
    target_link_libraries(apps_test PRIVATE konsolosappscore konsolosui Qt6::Test Qt6::Quick)
    target_compile_options(apps_test PRIVATE -Wall -Wextra)
    target_compile_definitions(apps_test PRIVATE KONSOLOS_EXAMPLE_DIR="${CMAKE_SOURCE_DIR}/examples/hello")
    add_test(NAME apps COMMAND apps_test)
    set_tests_properties(apps PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()
