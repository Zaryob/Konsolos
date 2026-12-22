find_package(Qt6 6.8 REQUIRED COMPONENTS Core DBus)

option(KONSOLOS_SYSMON_TESTS "konsolossysmon testlerini derle ve ctest'e ekle" ON)

add_library(konsolossysmon_core STATIC
    src/procreaders.h
    src/procreaders.cpp
    src/systemstats.h
    src/systemstats.cpp
    src/processmodel.h
    src/processmodel.cpp
    src/servicemodel.h
    src/servicemodel.cpp
    src/powercontrol.h
    src/powercontrol.cpp
    src/updatelist.h
    src/updatelist.cpp
)

set_target_properties(konsolossysmon_core PROPERTIES AUTOMOC ON)
target_include_directories(konsolossysmon_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(konsolossysmon_core PUBLIC Qt6::Core Qt6::DBus)
target_compile_features(konsolossysmon_core PUBLIC cxx_std_20)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(konsolossysmon_core PRIVATE -Wall -Wextra)
endif()

# QML module: Konsolos.System (drawing only; the back end stays in konsolossysmon_core)
find_package(Qt6 6.8 REQUIRED COMPONENTS Qml Quick)

qt_add_library(konsolossysmon STATIC)

qt_add_qml_module(konsolossysmon
    URI Konsolos.System
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/Konsolos/System
    QML_FILES
        qml/SystemApp.qml
        qml/GeneralPage.qml
        qml/ProcessPage.qml
        qml/ServicesPage.qml
        qml/ThemeCard.qml
        qml/ThemePage.qml
        qml/UpdatePage.qml
        qml/StatCard.qml
        qml/CoreBars.qml
        qml/Sparkline.qml
        qml/Format.js
    SOURCES
        qml/sysmonqmltypes.h
        qml/sysmonqmltypes.cpp
)

set_target_properties(konsolossysmon PROPERTIES AUTOMOC ON)
# Expose the QML type registration header to the generated typeregistration unit.
target_include_directories(konsolossysmon PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/qml)
target_link_libraries(konsolossysmon PUBLIC konsolossysmon_core Qt6::Quick Qt6::Qml)
target_link_libraries(konsolossysmon PRIVATE konsoloscommon konsoloscommonplugin)
target_compile_features(konsolossysmon PUBLIC cxx_std_20)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(konsolossysmon PRIVATE -Wall -Wextra)
endif()

if(COMMAND konsolos_add_translations)
    konsolos_add_translations(konsolossysmon)
endif()

if(KONSOLOS_SYSMON_TESTS)
    enable_testing()

    add_executable(konsolossysmon_procreaders_test tests/procreaders_test.cpp)
    target_link_libraries(konsolossysmon_procreaders_test PRIVATE konsolossysmon_core Qt6::Core)
    target_compile_features(konsolossysmon_procreaders_test PRIVATE cxx_std_20)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(konsolossysmon_procreaders_test PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME sysmon_procreaders COMMAND konsolossysmon_procreaders_test)

    add_executable(konsolossysmon_processmodel_test tests/processmodel_test.cpp)
    target_link_libraries(konsolossysmon_processmodel_test PRIVATE konsolossysmon_core Qt6::Core)
    target_compile_features(konsolossysmon_processmodel_test PRIVATE cxx_std_20)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(konsolossysmon_processmodel_test PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME sysmon_processmodel COMMAND konsolossysmon_processmodel_test)

    add_executable(konsolossysmon_servicemodel_test tests/servicemodel_test.cpp)
    target_link_libraries(konsolossysmon_servicemodel_test PRIVATE konsolossysmon_core Qt6::Core)
    target_compile_features(konsolossysmon_servicemodel_test PRIVATE cxx_std_20)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(konsolossysmon_servicemodel_test PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME sysmon_servicemodel COMMAND konsolossysmon_servicemodel_test)

    add_executable(konsolossysmon_updatelist_test tests/updatelist_test.cpp)
    target_link_libraries(konsolossysmon_updatelist_test PRIVATE konsolossysmon_core Qt6::Core)
    target_compile_features(konsolossysmon_updatelist_test PRIVATE cxx_std_20)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(konsolossysmon_updatelist_test PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME sysmon_updatelist COMMAND konsolossysmon_updatelist_test)
endif()
