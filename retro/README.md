# konsolos-retro

PocketTerm35 için libretro ön yüzü: oyun kitaplığı, çekirdek yükleme, ses, kare
zamanlaması, durum ve pil kaydı, oyun içi menü.

## Dosyalar

| Dosya | Ne yapıyor |
| --- | --- |
| `src/core_host.*` | Qt'siz çekirdek barındırıcı: `dlopen`, `retro_*` çağrıları, ortam istekleri, kare kuyruğu, ses halka tamponu, analog giriş, disk değiştirme, SRAM ve durum kaydı |
| `src/hw_render.*` | Ekran kartında çizen çekirdekler: sahne grafiğiyle paylaşılan OpenGL ES bağlamı, altı hedeflik halka, çitle eşitleme |
| `src/frame_pacer.*` | Qt'siz kare zamanlayıcı: 60 karelik oyunu 75 Hz ekrana *Akıcı* (karıştırarak) ya da *Keskin* eşler |
| `src/atomic_file.*` | Güç kesintisine dayanıklı yazım: geçici dosya, fsync, rename, dizin fsync |
| `src/audio_pipeline.*` | Qt'siz ses hattı: halka tampon, yeniden örnekleme, dinamik oran kontrolü |
| `src/audio_output.*` | QAudioSink ya da boş çıkış |
| `src/resampler_speex.cpp` | speexdsp yeniden örnekleyici (bulunursa; yoksa yerleşik kübik) |
| `src/session.*` | Emülasyon iş parçacığı (çekirdek burada yüklenir, çalışır ve boşaltılır), duraklatma, kaydet/yükle, SELECT+START menü tuşu, `input.json` |
| `src/app_controller.*` | Kitaplık ve oyun oturumları arasında geçiş; oyun başına yeni Session, çıkışta dlclose |
| `src/game_library.*` | Çekirdek ve oyun tarama, .info, favoriler, son oynananlar, süre |
| `src/ui_setup.*` | QML motoru ve tuş süzgeci kurulumu |
| `src/paths.h` | Ortak veri dizini |
| `src/input_mapper.*` | Qt'siz giriş eşleyici: tuş adları (`KEY_PAUSE`), analog çubuklar, SELECT+START menü birleşimi, tek başına SELECT/START için 60 ms bekleme, odak kaybında tuşları bırakma |
| `src/retro_view.*` | Oyun karesini Qt Quick sahnesinde çizen öğe; tam sayı / en-boy / gerdirme ölçekleme |
| `qml/Main.qml` | Pencere; kitaplık ekranları ile oyun katmanı arasında geçiş |
| `qml/SystemsScreen.qml`, `qml/GamesScreen.qml` | Retro-Systems ve Retro-Games tasarımları |
| `qml/PauseOverlay.qml` | Retro-Pause tasarımı: kaydet/yükle, disk, oyun ayarları |
| `config/input.json` | Linux tuş adı (`KEY_…`) ya da evtest numarası → libretro tuşu (varsayılanlar cihazda `evtest` ile ölçüldü; `~/.config/konsolos/retro/input.json` önceliklidir) |
| `tests/test_core.c`, `tests/test_hw_core.c` | Oyunsuz çalışan küçük test çekirdekleri: işlemcide ve OpenGL ES ile çizen |
| `tests/host_test.cpp` | Barındırıcıyı Qt olmadan test çekirdeğiyle çalıştırır |
| `tests/audio_test.cpp` | Ses hattı testi |
| `tests/input_test.cpp` | Giriş eşleyici testi |
| `tests/session_test.cpp` | Oturum testi (offscreen): yuva kaydı, küçük resim, JSON, sürüm uyarısı, otomatik yuva, SRAM |
| `tests/pacer_test.cpp` | Kare zamanlayıcı, titremeli saatlerle |
| `tests/hw_test.cpp` | Ekran kartı yolu uçtan uca; OpenGL ES yoksa atlanır |
| `tests/library_test.cpp` | Kitaplık testi |
| `tests/app_test.cpp` | Aynı süreçte oyun aç/kaydet ve çık |
| `tests/ui_test.cpp` | QML ekranlarında uçtan uca klavye gezintisi |
| `tests/fceumm_test.cpp`, `tests/nes_rom.h` | Kendi ürettiği NES ROM'uyla FCEUmm testi (`-DKONSOLOS_FCEUMM_CORE=...`) |
| `third_party/libretro/libretro.h` | libretro-common deposundaki başlık (MIT) |

## Derleme

Qt 6.4 ve sonrası (Raspberry Pi OS Bookworm 6.4.2 getiriyor).

```sh
sudo apt install cmake g++ pkg-config libspeexdsp-dev qt6-base-dev qt6-declarative-dev qt6-multimedia-dev \
  qml6-module-qtquick qml6-module-qtquick-window qml6-module-qtquick-layouts \
  qml6-module-qtqml-workerscript
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4
ctest --test-dir build --output-on-failure
```

## Çalıştırma

```sh
# Argümansız açılınca Sistemler ekranı (kitaplık kipi)
./build/konsolos-retro

# Kabuğun içinden (Wayland istemcisi olarak)
./build/konsolos-retro /yol/fceumm_libretro.so ~/Oyunlar/nes/oyun.nes

# Tek başına, kabuk olmadan
./build/konsolos-retro -platform eglfs /yol/fceumm_libretro.so ~/Oyunlar/nes/oyun.nes

# Test çekirdeğiyle, ekransız; 1,5 sn sonra görüntü alıp çıkar
QT_QPA_PLATFORM=offscreen KONSOLOS_SHOT=/tmp/oyun.png ./build/konsolos-retro ./build/konsolos_test_libretro.so
QT_QPA_PLATFORM=offscreen KONSOLOS_SHOT=/tmp/menu.png KONSOLOS_SHOT_MENU=1 ./build/konsolos-retro ./build/konsolos_test_libretro.so
```

- Oyunlar: `~/Oyunlar/<sistem>/` (nes, snes, gb, gbc, gba, md, psx, pce, sms, gg, ngp); kapaklar isteğe bağlı `~/Oyunlar/<sistem>/kapaklar/<oyun>.png`.
- Çekirdekler: `/usr/lib/konsolos/cores/` ve `~/.local/share/konsolos/retro/cores/`, yanında `.info` (ya da `/usr/share/libretro/info/`); sistem başına tercih `~/.config/konsolos/retro/cores.json`.
- Geliştirme için ortam değişkenleri: `KONSOLOS_GAMES_DIR`, `KONSOLOS_CORE_DIRS`, `KONSOLOS_DATA_DIR`, `KONSOLOS_CONFIG_DIR`; ekransız görüntü: `KONSOLOS_SHOT_SCREEN=games`, `KONSOLOS_SHOT_PLAY=<sıra>`.

SELECT + START menüyü açar. Menüde ok tuşları ve Enter; sağ/sol yuva seçer.
Tek başına SELECT ya da START oyuna 60 ms gecikmeyle gider. Pencere odağı kaybedince (kabukta SELECT basılı, Alt+Tab) basılı tuşlar bırakılır ve oyun duraklar. Cihazda Alt+SysRq kısayolları `system/sysctl/90-konsolos-sysrq.conf` ile kapatılır.
`KONSOLOS_SCANCODE_OFFSET` Qt'nin tuş kodu kaydırmasını ezer (Wayland'de 8, EGLFS'te 0 varsayılıyor).
`KONSOLOS_AUDIO=null` boş çıkışı seçer; `KONSOLOS_AUDIO_LOG=1` 5 saniyede bir ses günlüğü yazar.

## Kayıtlar

Hepsi `~/.local/share/konsolos/retro/` altında; her dosya geçici dosyaya yazılıp fsync ve rename ile yerine konuyor.

| Yol | İçerik |
| --- | --- |
| `saves/<oyun>.srm` | Pil kaydı; 30 saniyede bir yalnızca değiştiyse ve çıkışta yazılır |
| `states/<oyun>/slot1..3.state/.png/.json` | Durum yuvaları, 160x120 küçük resim, zaman ve çekirdek sürümü |
| `states/<oyun>/auto.*` | "Kaydet ve çık" yuvası; oyun yeniden açılınca kaldığın yerden devam |
| `system/` | BIOS dosyaları |

Çekirdek sürümü yuvadakinden farklıysa yükleme sürüm uyarısıyla durur (`LoadVersionMismatch`). Çekirdek yalnızca emülasyon iş parçacığında çağrılır; kaydet/yükle de bir komut kuyruğuyla orada çalışır.

## Ekran kartında çizen çekirdekler

Raspberry Pi 5 yalnızca OpenGL ES 3.1 sunar. OpenGL ES 2 ve 3 isteyen çekirdekler kabul edilir; masaüstü OpenGL ya da Vulkan isteyenler reddedilir.

`hw_test` ekransız `ctest` turunda atlanır (gerçek bir bağlam gerekir). Elle çalıştırmak için, `build/cmake/retro` içinde:

```sh
# Pi'nin ekran kartında, ekrana dokunmadan
echo '{"device":"/dev/dri/renderD128","headless":"640x480"}' > /tmp/bassiz.json
QT_QPA_PLATFORM=eglfs QT_QPA_EGLFS_INTEGRATION=eglfs_kms QT_QPA_EGLFS_KMS_CONFIG=/tmp/bassiz.json \
  QT_QPA_EGLFS_DISABLE_INPUT=1 KONSOLOS_AUDIO=null \
  ./hw_test ./konsolos_hw_test_libretro.so ./konsolos_test_libretro.so

# Masaüstünde
QT_QPA_PLATFORM=xcb QT_XCB_GL_INTEGRATION=xcb_egl KONSOLOS_AUDIO=null \
  xvfb-run -a ./hw_test ./konsolos_hw_test_libretro.so ./konsolos_test_libretro.so
```

## Bilinen eksikler

- Emülasyon sabit saatle ilerler, ekranın dikey eşitlemesine kilitli değildir; aradaki farkı `FramePacer` ve sesin dinamik oran denetimi kapatır.
- Tasarımdaki "Tüm oyunlarda ara" (Y) ve "Ayarlar" (START) ekranları yok; oyun türü, yılı ve oyuncu sayısı gösterilmiyor, kapaklar elle eklenir.
- Vulkan isteyen çekirdekler çalışmaz.
