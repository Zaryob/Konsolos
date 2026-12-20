find_package(Qt6 6.4 REQUIRED COMPONENTS Core DBus)

option(KONSOLOS_SYSMON_TESTS "pt35sysmon testlerini derle ve ctest'e ekle" ON)

add_library(pt35sysmon_core STATIC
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
)

set_target_properties(pt35sysmon_core PROPERTIES AUTOMOC ON)
target_include_directories(pt35sysmon_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(pt35sysmon_core PUBLIC Qt6::Core Qt6::DBus)
target_compile_features(pt35sysmon_core PUBLIC cxx_std_20)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(pt35sysmon_core PRIVATE -Wall -Wextra)
endif()

# QML modülü: Konsolos.System (yalnız çizim; arka uç pt35sysmon_core'da kalır)
find_package(Qt6 6.4 REQUIRED COMPONENTS Qml Quick)

qt_add_library(pt35sysmon STATIC)

qt_add_qml_module(pt35sysmon
    URI Konsolos.System
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/Konsolos/System
    QML_FILES
        qml/SystemApp.qml
        qml/GeneralPage.qml
        qml/ProcessPage.qml
        qml/ServicesPage.qml
        qml/StatCard.qml
        qml/CoreBars.qml
        qml/Sparkline.qml
        qml/Format.js
    SOURCES
        qml/sysmonqmltypes.h
        qml/sysmonqmltypes.cpp
)

set_target_properties(pt35sysmon PROPERTIES AUTOMOC ON)
# Expose the QML type registration header to the generated typeregistration unit.
target_include_directories(pt35sysmon PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/qml)
target_link_libraries(pt35sysmon PUBLIC pt35sysmon_core Qt6::Quick Qt6::Qml)
target_link_libraries(pt35sysmon PRIVATE pt35common pt35commonplugin)
target_compile_features(pt35sysmon PUBLIC cxx_std_20)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(pt35sysmon PRIVATE -Wall -Wextra)
endif()

if(COMMAND konsolos_add_translations)
    konsolos_add_translations(pt35sysmon)
endif()

if(KONSOLOS_SYSMON_TESTS)
    enable_testing()

    add_executable(pt35sysmon_procreaders_test tests/procreaders_test.cpp)
    target_link_libraries(pt35sysmon_procreaders_test PRIVATE pt35sysmon_core Qt6::Core)
    target_compile_features(pt35sysmon_procreaders_test PRIVATE cxx_std_20)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(pt35sysmon_procreaders_test PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME sysmon_procreaders COMMAND pt35sysmon_procreaders_test)

    add_executable(pt35sysmon_processmodel_test tests/processmodel_test.cpp)
    target_link_libraries(pt35sysmon_processmodel_test PRIVATE pt35sysmon_core Qt6::Core)
    target_compile_features(pt35sysmon_processmodel_test PRIVATE cxx_std_20)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(pt35sysmon_processmodel_test PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME sysmon_processmodel COMMAND pt35sysmon_processmodel_test)

    add_executable(pt35sysmon_servicemodel_test tests/servicemodel_test.cpp)
    target_link_libraries(pt35sysmon_servicemodel_test PRIVATE pt35sysmon_core Qt6::Core)
    target_compile_features(pt35sysmon_servicemodel_test PRIVATE cxx_std_20)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(pt35sysmon_servicemodel_test PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME sysmon_servicemodel COMMAND pt35sysmon_servicemodel_test)
endif()
