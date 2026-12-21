find_package(Qt6 6.4 REQUIRED COMPONENTS Core DBus)

option(KONSOLOS_FILES_TESTS "pt35files testlerini derle ve ctest'e ekle" ON)

add_library(pt35files_core STATIC
    src/dirmodel.h
    src/dirmodel.cpp
    src/fileops.h
    src/fileops.cpp
    src/drives.h
    src/drives.cpp
    src/preview.h
    src/preview.cpp
    src/places.h
    src/places.cpp
)

set_target_properties(pt35files_core PROPERTIES AUTOMOC ON)
target_include_directories(pt35files_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(pt35files_core PUBLIC Qt6::Core Qt6::DBus)
target_compile_features(pt35files_core PUBLIC cxx_std_20)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(pt35files_core PRIVATE -Wall -Wextra)
endif()

if(KONSOLOS_FILES_TESTS)
    enable_testing()
    find_package(Qt6 6.4 REQUIRED COMPONENTS Test)

    function(pt35files_add_test name source)
        add_executable(pt35files_${name}_test ${source})
        target_link_libraries(pt35files_${name}_test PRIVATE pt35files_core Qt6::Core Qt6::Test)
        target_compile_features(pt35files_${name}_test PRIVATE cxx_std_20)
        if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
            target_compile_options(pt35files_${name}_test PRIVATE -Wall -Wextra)
        endif()
        add_test(NAME files_${name} COMMAND pt35files_${name}_test)
    endfunction()

    pt35files_add_test(text tests/tst_text.cpp)
    pt35files_add_test(git tests/tst_git.cpp)
    pt35files_add_test(dirmodel tests/tst_dirmodel.cpp)
    pt35files_add_test(fileops tests/tst_fileops.cpp)
endif()
