# Media app ("Kadran"): MPD music player with a VFD look. In-process app of
# the shell, linked as a static QML module.
find_package(Qt6 6.8 REQUIRED COMPONENTS Concurrent Core Network OpenGL Qml Quick Test)
# Video through libmpv's render API (Debian: libmpv-dev).
find_package(PkgConfig REQUIRED)
pkg_check_modules(MPV REQUIRED IMPORTED_TARGET mpv)

qt_add_library(konsolosmedia STATIC)

qt_add_qml_module(konsolosmedia
    URI Konsolos.Media
    VERSION 1.0
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/Konsolos/Media
    RESOURCE_PREFIX /qt/qml
    QML_FILES
        qml/MediaApp.qml
        qml/PlayerPage.qml
        qml/OutputPicker.qml
        qml/LibraryPage.qml
        qml/SpectrumBars.qml
        qml/MediaGlyph.qml
        qml/VideoPlayer.qml
        qml/VideoListPage.qml
        qml/RadioPage.qml
        qml/PodcastPage.qml
        qml/SearchBox.qml
    SOURCES
        src/mpdprotocol.h src/mpdprotocol.cpp
        src/mpdconnection.h src/mpdconnection.cpp
        src/musicplayer.h src/musicplayer.cpp
        src/spectrum.h src/spectrum.cpp
        src/mediastatus.h src/mediastatus.cpp
        src/videoview.h src/videoview.cpp
        src/web.h src/web.cpp
        src/localserver.h src/localserver.cpp
        src/hlsrelay.h src/hlsrelay.cpp
        src/filerelay.h src/filerelay.cpp
        src/radiobrowser.h src/radiobrowser.cpp
        src/podcastfeed.h src/podcastfeed.cpp
        src/podcasts.h src/podcasts.cpp
)

target_include_directories(konsolosmedia PUBLIC src)
target_link_libraries(konsolosmedia PUBLIC
    Qt6::Concurrent Qt6::Core Qt6::Network Qt6::OpenGL Qt6::Qml Qt6::Quick
    PkgConfig::MPV
    konsoloscommon konsoloscommonplugin
)
target_compile_options(konsolosmedia PRIVATE -Wall -Wextra)
target_compile_definitions(konsolosmedia PRIVATE KONSOLOS_VERSION="${CMAKE_PROJECT_VERSION}")

konsolos_add_translations(konsolosmedia)

option(KONSOLOS_MEDIA_TESTS "Build the Kadran tests" ON)
if(KONSOLOS_MEDIA_TESTS)
    enable_testing()
    qt_add_executable(media_test
        tests/tst_media.cpp
        src/mpdprotocol.cpp
        src/mpdconnection.cpp
        src/musicplayer.cpp
        src/spectrum.cpp
        src/web.cpp
        src/localserver.cpp
        src/hlsrelay.cpp
        src/filerelay.cpp
        src/radiobrowser.cpp
        src/podcastfeed.cpp
        src/podcasts.cpp
    )
    target_include_directories(media_test PRIVATE src)
    target_link_libraries(media_test PRIVATE Qt6::Concurrent Qt6::Core Qt6::Network Qt6::Qml Qt6::Test)
    target_compile_options(media_test PRIVATE -Wall -Wextra)
    target_compile_definitions(media_test PRIVATE KONSOLOS_VERSION="${CMAKE_PROJECT_VERSION}")
    add_test(NAME media COMMAND media_test)

    # Development tool (not installed): screenshot of a playing video.
    qt_add_executable(videoshot dev/videoshot.cpp)
    target_link_libraries(videoshot PRIVATE konsolosmedia konsolosmediaplugin konsoloscommonplugin Qt6::Quick)
    set_tests_properties(media PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()
