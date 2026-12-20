cmake_minimum_required(VERSION 3.21)
project(pt35-retro VERSION 0.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# libretro.h: libretro-common deposundaki başlık (MIT). Depoya kopyalanabilir
# ya da -DLIBRETRO_INCLUDE_DIR=... ile gösterilir.
set(LIBRETRO_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/libretro" CACHE PATH "libretro.h dizini")
if(NOT EXISTS "${LIBRETRO_INCLUDE_DIR}/libretro.h")
    message(FATAL_ERROR "libretro.h bulunamadı: ${LIBRETRO_INCLUDE_DIR}")
endif()

# İsteğe bağlı speexdsp; bulunursa varsayılan yeniden örnekleyici olur.
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(SPEEXDSP QUIET IMPORTED_TARGET speexdsp)
endif()
option(PT35_USE_SPEEXDSP "speexdsp ile yeniden örnekle (bulunursa)" ON)

# Qt'ye bağımlı olmayan çekirdek barındırıcı, ses hattı ve tuş eşleme (testlerde tek başına)
add_library(pt35retro_core STATIC
    src/core_host.cpp
    src/atomic_file.cpp
    src/audio_pipeline.cpp
    src/input_mapper.cpp)
target_include_directories(pt35retro_core PUBLIC src "${LIBRETRO_INCLUDE_DIR}")
target_link_libraries(pt35retro_core PUBLIC ${CMAKE_DL_LIBS})
if(PT35_USE_SPEEXDSP AND SPEEXDSP_FOUND)
    target_sources(pt35retro_core PRIVATE src/resampler_speex.cpp)
    target_compile_definitions(pt35retro_core PUBLIC PT35_HAVE_SPEEXDSP)
    target_link_libraries(pt35retro_core PUBLIC PkgConfig::SPEEXDSP)
    message(STATUS "pt35-retro: yeniden örnekleyici speexdsp")
else()
    message(STATUS "pt35-retro: yeniden örnekleyici kübik (speexdsp yok)")
endif()
set_target_properties(pt35retro_core PROPERTIES POSITION_INDEPENDENT_CODE ON)

option(PT35_BUILD_APP "Qt uygulamasını derle" ON)
if(PT35_BUILD_APP)
    # Raspberry Pi OS Bookworm Qt 6.4.2 getiriyor; Trixie 6.8. En düşük 6.4 hedefleniyor.
    # Qml/Network, paylaşılan PT35 modülü için gerekli; Test, app_test için.
    find_package(Qt6 6.4 REQUIRED COMPONENTS Gui Quick Qml Network Multimedia Test)
    qt_standard_project_setup()
    include(GNUInstallDirs)

    # Ortak PT35 QML modülü (tema, durum çubuğu, ipuçları). Üst düzey derlemede
    # modül zaten eklenmişse yeniden eklenmez.
    if(NOT TARGET pt35common)
        add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../common" "${CMAKE_CURRENT_BINARY_DIR}/common")
    endif()

    # Oturum mantığı uygulama ve testlerce paylaşılır.
    add_library(pt35retro_session STATIC src/session.cpp src/session.h)
    target_link_libraries(pt35retro_session PUBLIC pt35retro_core Qt6::Gui Qt6::Quick Qt6::Multimedia)
    set_target_properties(pt35retro_session PROPERTIES POSITION_INDEPENDENT_CODE ON)

    qt_add_executable(pt35-retro
        src/main.cpp
        src/app_controller.cpp
        src/retro_view.cpp
        src/audio_output.cpp
        src/game_library.cpp
        src/game_library.h)
    qt_add_qml_module(pt35-retro
        URI Pt35Retro
        VERSION 1.0
        QML_FILES
            qml/Main.qml
            qml/PauseOverlay.qml
            qml/MenuRow.qml
            qml/MenuHints.qml
            qml/MenuIcon.qml
            qml/SlotCard.qml
        SOURCES src/session.h src/retro_view.h src/audio_output.h src/app_controller.h
        RESOURCES config/input.json
        RESOURCE_PREFIX /
    )
    target_link_libraries(pt35-retro PRIVATE
        pt35retro_session Qt6::Gui Qt6::Quick Qt6::Multimedia
        pt35common pt35commonplugin)

    install(TARGETS pt35-retro RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()

option(PT35_RETRO_BUILD_TESTS "Testleri derle" ON)
if(PT35_RETRO_BUILD_TESTS)
    # Testler: kendi küçük test çekirdeğimiz + barındırıcıyı başsız çalıştıran program
    add_library(pt35_test_core MODULE tests/test_core.c)
    target_include_directories(pt35_test_core PRIVATE "${LIBRETRO_INCLUDE_DIR}")
    set_target_properties(pt35_test_core PROPERTIES PREFIX "" OUTPUT_NAME "pt35_test_libretro")

    add_executable(host_test tests/host_test.cpp)
    target_link_libraries(host_test PRIVATE pt35retro_core)

    add_executable(audio_test tests/audio_test.cpp)
    target_link_libraries(audio_test PRIVATE pt35retro_core)

    add_executable(input_test tests/input_test.cpp)
    target_link_libraries(input_test PRIVATE pt35retro_core)

    if(PROJECT_IS_TOP_LEVEL)
        enable_testing()
    endif()

    if(PT35_BUILD_APP)
        add_executable(session_test tests/session_test.cpp)
        target_link_libraries(session_test PRIVATE
            pt35retro_session pt35retro_core Qt6::Gui Qt6::Quick Qt6::Multimedia)
        file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/session_test_home")
        add_test(NAME session_test COMMAND session_test $<TARGET_FILE:pt35_test_core>)
        set_tests_properties(session_test PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;HOME=${CMAKE_CURRENT_BINARY_DIR}/session_test_home")

        # Oyun kütüphanesi: yalnızca Qt Core + atomik yazım
        add_executable(library_test
            tests/library_test.cpp
            src/game_library.cpp
            src/game_library.h)
        target_link_libraries(library_test PRIVATE pt35retro_core Qt6::Core)
        add_test(NAME library_test COMMAND library_test)

        # Uygulama akışı: kütüphaneden aç, kaydet-çık, aynı çekirdeği yeniden yükle
        add_executable(app_test
            tests/app_test.cpp
            src/app_controller.cpp
            src/app_controller.h
            src/audio_output.cpp
            src/game_library.cpp
            src/game_library.h)
        target_link_libraries(app_test PRIVATE
            pt35retro_session pt35retro_core
            Qt6::Gui Qt6::Quick Qt6::Multimedia Qt6::Test)
        add_test(NAME app_test COMMAND app_test $<TARGET_FILE:pt35_test_core>)
        set_tests_properties(app_test PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;PT35_AUDIO=null")
    endif()

    add_test(NAME host_test COMMAND host_test $<TARGET_FILE:pt35_test_core>)
    add_test(NAME audio_test COMMAND audio_test)
    add_test(NAME input_test COMMAND input_test)

    # İsteğe bağlı: gerçek FCEUmm çekirdeğiyle uçtan uca test
    set(PT35_FCEUMM_CORE "" CACHE FILEPATH "FCEUmm çekirdeği (isteğe bağlı gerçek çekirdek testi)")
    if(PT35_FCEUMM_CORE)
        add_executable(fceumm_test tests/fceumm_test.cpp)
        target_link_libraries(fceumm_test PRIVATE pt35retro_core)
        add_test(NAME fceumm_test COMMAND fceumm_test "${PT35_FCEUMM_CORE}")

        if(TARGET app_test)
            add_test(NAME app_test_fceumm
                     COMMAND app_test "${PT35_FCEUMM_CORE}" "@nesrom")
            set_tests_properties(app_test_fceumm PROPERTIES
                ENVIRONMENT "QT_QPA_PLATFORM=offscreen;PT35_AUDIO=null")
        endif()
    endif()
endif()
