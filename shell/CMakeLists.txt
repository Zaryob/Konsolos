find_package(Qt6 REQUIRED COMPONENTS WaylandCompositor DBus)

# Testler varsayılan olarak derlenir; cihaz imajında kapatılabilir.
option(KONSOLOS_SHELL_TESTS "pt35-shell testlerini derle ve ctest'e ekle" ON)
# Yalnızca otomatik testler: PT35_LOCK_FAKE_PASSWORD ile sahte parola doğrulaması.
option(KONSOLOS_SHELL_TESTING "kilit ekranı için sahte parola doğrulamasını derle" OFF)

qt_add_executable(pt35-shell
    src/main.cpp
    src/apps_strings.cpp
    src/inputrouter_logic.h
    src/inputrouter_logic.cpp
    src/logindwatcher.h
    src/logindwatcher.cpp
)

qt_add_qml_module(pt35-shell
    URI PT35.Shell
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    QML_FILES
        qml/Main.qml
        qml/Home.qml
        qml/AppTile.qml
        qml/AppIcon.qml
        qml/QuickSettings.qml
        qml/NavSwitcher.qml
        qml/Toast.qml
        qml/LockScreen.qml
    SOURCES
        src/launcher.h src/launcher.cpp
        src/pamauth.h src/pamauth.cpp
        src/inputrouter.h src/inputrouter.cpp
        src/apphost.h src/apphost.cpp
)

# Yapılandırma dosyası bulunamazsa kullanılacak varsayılan uygulama listesi
qt_add_resources(pt35-shell "pt35data"
    PREFIX /pt35
    BASE data
    FILES data/apps.json
)

target_include_directories(pt35-shell PRIVATE src)
target_link_libraries(pt35-shell PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Network Qt6::WaylandCompositor Qt6::DBus
    pt35common pt35commonplugin
)

# Sistem uygulaması süreç içinde çalışır; modül statik bağlanır ve
# Q_IMPORT_QML_PLUGIN ile kaydedilir.
if(TARGET pt35sysmon AND TARGET pt35sysmonplugin)
    target_link_libraries(pt35-shell PRIVATE pt35sysmon pt35sysmonplugin)
    target_compile_definitions(pt35-shell PRIVATE KONSOLOS_HAVE_SYSMON)
endif()

# SSH uygulaması da süreç içinde çalışır; listeyi ve formu kabuk açar.
if(TARGET pt35ssh AND TARGET pt35sshplugin)
    target_link_libraries(pt35-shell PRIVATE pt35ssh pt35sshplugin)
    target_compile_definitions(pt35-shell PRIVATE KONSOLOS_HAVE_SSH)
endif()

# Ağ uygulaması süreç içinde çalışır; Wi-Fi, kablo, VPN ve araçlar aynı modülde.
if(TARGET pt35network AND TARGET pt35networkplugin)
    target_link_libraries(pt35-shell PRIVATE pt35network pt35networkplugin)
    target_compile_definitions(pt35-shell PRIVATE KONSOLOS_HAVE_NETWORK)
endif()

# Dosyalar uygulaması süreç içinde çalışır; liste, sürücüler ve önizleme aynı modülde.
if(TARGET pt35files AND TARGET pt35filesplugin)
    target_link_libraries(pt35-shell PRIVATE pt35files pt35filesplugin)
    target_compile_definitions(pt35-shell PRIVATE KONSOLOS_HAVE_FILES)
endif()

# Terminal uygulaması da süreç içinde çalışır; qterminal yerine kullanılır.
# Modül derlenmemişse kabuk dış pt35-term'i başlatmaya devam eder.
if(TARGET pt35term)
    target_link_libraries(pt35-shell PRIVATE pt35term)
    if(TARGET pt35termplugin)
        target_link_libraries(pt35-shell PRIVATE pt35termplugin)
    endif()
    target_compile_definitions(pt35-shell PRIVATE KONSOLOS_HAVE_TERM)
endif()

# PAM: kilit ekranı parola doğrulaması. Bulunamazsa her zaman başarısız olan
# sahte sürüm derlenir; macOS/geliştirme derlemeleri de çalışır.
find_library(PAM_LIBRARY pam)
find_path(PAM_INCLUDE_DIR security/pam_appl.h)
if(PAM_LIBRARY AND PAM_INCLUDE_DIR)
    target_compile_definitions(pt35-shell PRIVATE PT35_HAVE_PAM)
    target_include_directories(pt35-shell PRIVATE ${PAM_INCLUDE_DIR})
    target_link_libraries(pt35-shell PRIVATE ${PAM_LIBRARY})
else()
    message(WARNING "libpam bulunamadı: kilit ekranı doğrulaması 'PAM yok' ile başarısız olur.")
endif()

if(KONSOLOS_SHELL_TESTING)
    target_compile_definitions(pt35-shell PRIVATE KONSOLOS_SHELL_TESTING)
endif()

konsolos_add_translations(pt35-shell)

install(TARGETS pt35-shell RUNTIME DESTINATION bin)
install(FILES data/apps.json DESTINATION share/pt35)

if(KONSOLOS_SHELL_TESTS)
    enable_testing()

    add_executable(shell_inputrouter_test
        tests/inputrouter_test.cpp
        src/inputrouter_logic.cpp
    )
    target_include_directories(shell_inputrouter_test PRIVATE src)
    target_compile_features(shell_inputrouter_test PRIVATE cxx_std_20)
    add_test(NAME shell_inputrouter COMMAND shell_inputrouter_test)
endif()
