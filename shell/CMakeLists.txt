find_package(Qt6 REQUIRED COMPONENTS WaylandCompositor DBus)

# libdrm isteğe bağlı: bulunamazsa DisplayPower available=false kalır.
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(LIBDRM IMPORTED_TARGET libdrm)
endif()

# Testler varsayılan olarak derlenir; cihaz imajında kapatılabilir.
option(KONSOLOS_SHELL_TESTS "konsolos-shell testlerini derle ve ctest'e ekle" ON)
# Yalnızca otomatik testler: KONSOLOS_LOCK_FAKE_PASSWORD ile sahte parola doğrulaması.
option(KONSOLOS_SHELL_TESTING "kilit ekranı için sahte parola doğrulamasını derle" OFF)

qt_add_executable(konsolos-shell
    src/main.cpp
    src/apps_strings.cpp
    src/inputrouter_logic.h
    src/inputrouter_logic.cpp
    src/logindwatcher.h
    src/logindwatcher.cpp
    src/displaypower.h
    src/displaypower.cpp
    src/notifierbus.h
    src/notifierbus.cpp
)

qt_add_qml_module(konsolos-shell
    URI Konsolos.Shell
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    QML_FILES
        qml/Main.qml
        qml/Home.qml
        qml/AppTile.qml
        qml/AppIcon.qml
        qml/QuickSettings.qml
        qml/NavSwitcher.qml
        qml/LockScreen.qml
    SOURCES
        src/launcher.h src/launcher.cpp
        src/pamauth.h src/pamauth.cpp
        src/inputrouter.h src/inputrouter.cpp
        src/apphost.h src/apphost.cpp
)

# Yapılandırma dosyası bulunamazsa kullanılacak varsayılan uygulama listesi
qt_add_resources(konsolos-shell "konsolosdata"
    PREFIX /konsolos
    BASE data
    FILES data/apps.json
)

target_include_directories(konsolos-shell PRIVATE src)
target_link_libraries(konsolos-shell PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Network Qt6::WaylandCompositor Qt6::DBus
    konsoloscommon konsoloscommonplugin
    konsolosassistant konsolosassistantplugin
)

# Media app ("Kadran") runs in the shell.
if(TARGET konsolosmedia AND TARGET konsolosmediaplugin)
    target_link_libraries(konsolos-shell PRIVATE konsolosmedia konsolosmediaplugin)
    target_compile_definitions(konsolos-shell PRIVATE KONSOLOS_HAVE_MEDIA)
endif()

# "Uygulamalar": built-in and community apps, package install.
if(TARGET konsolosapps AND TARGET konsolosappsplugin)
    target_link_libraries(konsolos-shell PRIVATE konsolosapps konsolosappsplugin)
    target_compile_definitions(konsolos-shell PRIVATE KONSOLOS_HAVE_APPS)
endif()

# GPIO panel ("Pinler"), Linux only.
if(TARGET konsolospins AND TARGET konsolospinsplugin)
    target_link_libraries(konsolos-shell PRIVATE konsolospins konsolospinsplugin)
    target_compile_definitions(konsolos-shell PRIVATE KONSOLOS_HAVE_PINS)
endif()

# Gerçek DPMS yalnızca libdrm bulunduğunda derlenir.
if(LIBDRM_FOUND)
    target_link_libraries(konsolos-shell PRIVATE PkgConfig::LIBDRM)
    target_compile_definitions(konsolos-shell PRIVATE KONSOLOS_HAVE_LIBDRM)
endif()

# Sistem uygulaması süreç içinde çalışır; modül statik bağlanır ve
# Q_IMPORT_QML_PLUGIN ile kaydedilir.
if(TARGET konsolossysmon AND TARGET konsolossysmonplugin)
    target_link_libraries(konsolos-shell PRIVATE konsolossysmon konsolossysmonplugin)
    target_compile_definitions(konsolos-shell PRIVATE KONSOLOS_HAVE_SYSMON)
endif()

# SSH uygulaması da süreç içinde çalışır; listeyi ve formu kabuk açar.
if(TARGET konsolosssh AND TARGET konsolossshplugin)
    target_link_libraries(konsolos-shell PRIVATE konsolosssh konsolossshplugin)
    target_compile_definitions(konsolos-shell PRIVATE KONSOLOS_HAVE_SSH)
endif()

# Ağ uygulaması süreç içinde çalışır; Wi-Fi, kablo, VPN ve araçlar aynı modülde.
if(TARGET konsolosnetwork AND TARGET konsolosnetworkplugin)
    target_link_libraries(konsolos-shell PRIVATE konsolosnetwork konsolosnetworkplugin)
    target_compile_definitions(konsolos-shell PRIVATE KONSOLOS_HAVE_NETWORK)
endif()

# Dosyalar uygulaması süreç içinde çalışır; liste, sürücüler ve önizleme aynı modülde.
if(TARGET konsolosfiles AND TARGET konsolosfilesplugin)
    target_link_libraries(konsolos-shell PRIVATE konsolosfiles konsolosfilesplugin)
    target_compile_definitions(konsolos-shell PRIVATE KONSOLOS_HAVE_FILES)
endif()

# Terminal uygulaması da süreç içinde çalışır; qterminal yerine kullanılır.
# Modül derlenmemişse kabuk dış konsolos-term'i başlatmaya devam eder.
if(TARGET konsolosterm)
    target_link_libraries(konsolos-shell PRIVATE konsolosterm)
    if(TARGET konsolostermplugin)
        target_link_libraries(konsolos-shell PRIVATE konsolostermplugin)
    endif()
    target_compile_definitions(konsolos-shell PRIVATE KONSOLOS_HAVE_TERM)
endif()

# PAM: kilit ekranı parola doğrulaması. Bulunamazsa her zaman başarısız olan
# sahte sürüm derlenir; macOS/geliştirme derlemeleri de çalışır.
find_library(PAM_LIBRARY pam)
find_path(PAM_INCLUDE_DIR security/pam_appl.h)
if(PAM_LIBRARY AND PAM_INCLUDE_DIR)
    target_compile_definitions(konsolos-shell PRIVATE KONSOLOS_HAVE_PAM)
    target_include_directories(konsolos-shell PRIVATE ${PAM_INCLUDE_DIR})
    target_link_libraries(konsolos-shell PRIVATE ${PAM_LIBRARY})
else()
    message(WARNING "libpam bulunamadı: kilit ekranı doğrulaması 'PAM yok' ile başarısız olur.")
endif()

if(KONSOLOS_SHELL_TESTING)
    target_compile_definitions(konsolos-shell PRIVATE KONSOLOS_SHELL_TESTING)
endif()

konsolos_add_translations(konsolos-shell)

install(TARGETS konsolos-shell RUNTIME DESTINATION bin)
install(FILES data/apps.json DESTINATION share/konsolos)

if(KONSOLOS_SHELL_TESTS)
    enable_testing()

    add_executable(shell_inputrouter_test
        tests/inputrouter_test.cpp
        src/inputrouter_logic.cpp
    )
    target_include_directories(shell_inputrouter_test PRIVATE src)
    target_compile_features(shell_inputrouter_test PRIVATE cxx_std_20)
    add_test(NAME shell_inputrouter COMMAND shell_inputrouter_test)

    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(shell_notifier_test
        tests/notifier_test.cpp
        ${CMAKE_SOURCE_DIR}/common/src/notifier.cpp
    )
    target_include_directories(shell_notifier_test PRIVATE ${CMAKE_SOURCE_DIR}/common/src)
    target_link_libraries(shell_notifier_test PRIVATE Qt6::Core Qt6::Qml Qt6::Test)
    add_test(NAME shell_notifier COMMAND shell_notifier_test)
    set_tests_properties(shell_notifier PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    qt_add_executable(shell_translations_test
        tests/translations_test.cpp
        ${CMAKE_SOURCE_DIR}/common/src/translations.cpp
    )
    target_include_directories(shell_translations_test PRIVATE ${CMAKE_SOURCE_DIR}/common/src)
    target_link_libraries(shell_translations_test PRIVATE Qt6::Core Qt6::Test)
    konsolos_add_translations(shell_translations_test)
    add_test(NAME shell_translations COMMAND shell_translations_test)
endif()
