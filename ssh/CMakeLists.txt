find_package(Qt6 6.4 REQUIRED COMPONENTS Core Network)

option(KONSOLOS_SSH_TESTS "pt35ssh_core testlerini derle ve ctest'e ekle" ON)

add_library(pt35ssh_core STATIC
    src/sshconfigfile.h
    src/sshconfigfile.cpp
    src/serverstore.h
    src/serverstore.cpp
    src/reachability.h
    src/reachability.cpp
    src/sshtools.h
    src/sshtools.cpp
)

set_target_properties(pt35ssh_core PROPERTIES AUTOMOC ON)
target_include_directories(pt35ssh_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(pt35ssh_core PUBLIC Qt6::Core Qt6::Network)
target_compile_features(pt35ssh_core PUBLIC cxx_std_20)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(pt35ssh_core PRIVATE -Wall -Wextra)
endif()

if(KONSOLOS_SSH_TESTS)
    enable_testing()

    set(KONSOLOS_SSH_TEST_SOURCES
        sshconfigfile
        serverstore
        reachability
        sshtools
    )

    foreach(name IN LISTS KONSOLOS_SSH_TEST_SOURCES)
        add_executable(pt35ssh_${name}_test tests/${name}_test.cpp)
        target_link_libraries(pt35ssh_${name}_test PRIVATE pt35ssh_core Qt6::Core Qt6::Network)
        target_compile_features(pt35ssh_${name}_test PRIVATE cxx_std_20)
        if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
            target_compile_options(pt35ssh_${name}_test PRIVATE -Wall -Wextra)
        endif()
        add_test(NAME ssh_${name} COMMAND pt35ssh_${name}_test)
    endforeach()
endif()
