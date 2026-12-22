# Offline assistant ("Kâtip"): llama-server lifecycle, prompt building and the
# panel, and the diagnosis of a screen. Linked into the shell as a static QML module.
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Network Qml Quick Test)

qt_add_library(konsolosassistant STATIC)

qt_add_qml_module(konsolosassistant
    URI Konsolos.Assistant
    VERSION 1.0
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/Konsolos/Assistant
    RESOURCE_PREFIX /qt/qml
    QML_FILES
        qml/AssistantPanel.qml
    SOURCES
        src/assistant.h src/assistant.cpp
        src/assistantprompt.h src/assistantprompt.cpp
        src/httptransport.h src/httptransport.cpp
        src/intent.h src/intent.cpp
        src/screenreport.h src/screenreport.cpp
        src/filereport.cpp
        src/packagereport.cpp
        src/appreport.cpp
        src/screenfacts.h src/screenfacts.cpp
)

target_include_directories(konsolosassistant PUBLIC src)
target_link_libraries(konsolosassistant PUBLIC
    Qt6::Core Qt6::Network Qt6::Qml Qt6::Quick
    konsoloscommon konsoloscommonplugin
)
target_compile_options(konsolosassistant PRIVATE -Wall -Wextra)

konsolos_add_translations(konsolosassistant)

option(KONSOLOS_ASSISTANT_TESTS "Build the Katip tests" ON)
if(KONSOLOS_ASSISTANT_TESTS)
    enable_testing()
    qt_add_executable(assistant_test
        tests/tst_assistant.cpp
        src/assistant.cpp
        src/assistantprompt.cpp
        src/httptransport.cpp
        src/intent.cpp
    )
    target_include_directories(assistant_test PRIVATE src)
    target_link_libraries(assistant_test PRIVATE Qt6::Core Qt6::Network Qt6::Qml Qt6::Test)
    target_compile_options(assistant_test PRIVATE -Wall -Wextra)
    add_test(NAME assistant COMMAND assistant_test)
    set_tests_properties(assistant PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    qt_add_executable(screenreport_test
        tests/tst_screenreport.cpp
        src/screenreport.cpp
        src/filereport.cpp
        src/packagereport.cpp
        src/appreport.cpp
    )
    target_include_directories(screenreport_test PRIVATE src)
    target_link_libraries(screenreport_test PRIVATE Qt6::Core Qt6::Test)
    target_compile_options(screenreport_test PRIVATE -Wall -Wextra)
    add_test(NAME screenreport COMMAND screenreport_test)
endif()
