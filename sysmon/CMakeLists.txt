find_package(Qt6 6.4 REQUIRED COMPONENTS Core)

option(KONSOLOS_SYSMON_TESTS "pt35sysmon testlerini derle ve ctest'e ekle" ON)

add_library(pt35sysmon_core STATIC
    src/procreaders.h
    src/procreaders.cpp
    src/systemstats.h
    src/systemstats.cpp
    src/processmodel.h
    src/processmodel.cpp
)

set_target_properties(pt35sysmon_core PROPERTIES AUTOMOC ON)
target_include_directories(pt35sysmon_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(pt35sysmon_core PUBLIC Qt6::Core)
target_compile_features(pt35sysmon_core PUBLIC cxx_std_20)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(pt35sysmon_core PRIVATE -Wall -Wextra)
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
endif()
