# GPIO panel ("Pinler"): live 40-pin header through the GPIO character
# device, I2C scan, PWM state. Linux only; in-process app of the shell.
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Qml Quick Test)

qt_add_library(konsolospins STATIC)

qt_add_qml_module(konsolospins
    URI Konsolos.Pins
    VERSION 1.0
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/Konsolos/Pins
    RESOURCE_PREFIX /qt/qml
    QML_FILES
        qml/PinsApp.qml
        qml/HeaderPage.qml
        qml/BusPage.qml
    SOURCES
        src/pinheader.h src/pinheader.cpp
        src/pinboard.h src/pinboard.cpp
        src/i2cscanner.h src/i2cscanner.cpp
)

target_include_directories(konsolospins PUBLIC src)
target_link_libraries(konsolospins PUBLIC
    Qt6::Core Qt6::Qml Qt6::Quick
    konsoloscommon konsoloscommonplugin
)
target_compile_options(konsolospins PRIVATE -Wall -Wextra)

konsolos_add_translations(konsolospins)

option(KONSOLOS_PINS_TESTS "Pinler testlerini derle" ON)
if(KONSOLOS_PINS_TESTS)
    enable_testing()
    qt_add_executable(pins_test
        tests/tst_pins.cpp
        src/pinheader.cpp
        src/pinboard.cpp
        src/i2cscanner.cpp
    )
    target_include_directories(pins_test PRIVATE src)
    target_link_libraries(pins_test PRIVATE Qt6::Core Qt6::Qml Qt6::Test)
    target_compile_options(pins_test PRIVATE -Wall -Wextra)
    add_test(NAME pins COMMAND pins_test)
    set_tests_properties(pins PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()
