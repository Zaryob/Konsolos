# konsolos-retro iskeleti

PocketTerm35 için libretro ön yüzünün ilk hâli. Mimari dokümanındaki
MVP adımlarından 2 ve 3'ün başlangıcı: çekirdek yükleme, yazılım
çekirdeklerinin görüntüsü, giriş eşlemesi, durum kaydı, pil kaydı ve
oyun içi menünün QML iskeleti. Dikey eşitlemeye kilitli
zamanlama ve GPU çekirdekleri henüz yok.

## Dosyalar

| Dosya | Ne yapıyor |
| --- | --- |
| `src/core_host.*` | Qt'siz çekirdek barındırıcı: `dlopen`, `retro_*` çağrıları, ortam istekleri, üçlü görüntü tamponu, ses halka tamponu, SRAM ve durum kaydı |
| `src/atomic_file.*` | Güç kesintisine dayanıklı yazım: geçici dosya, fsync, rename, dizin fsync |
| `src/audio_pipeline.*` | Qt'siz ses hattı: halka tampon, yeniden örnekleme, dinamik oran kontrolü |
| `src/audio_output.*` | QAudioSink ya da boş çıkış |
| `src/resampler_speex.cpp` | speexdsp yeniden örnekleyici (bulunursa; yoksa yerleşik kübik) |
| `src/session.*` | Emülasyon iş parçacığı, duraklatma, kaydet/yükle, SELECT+START menü tuşu, `input.json` |
| `src/app_controller.*` | Kitaplık ve oyun oturumları arasında geçiş; oyun başına yeni Session, çıkışta dlclose |
| `src/game_library.*` | Çekirdek ve oyun tarama, .info, favoriler, son oynananlar, süre |
| `src/ui_setup.*` | QML motoru ve tuş süzgeci kurulumu |
| `src/paths.h` | Ortak veri dizini |
| `src/input_mapper.*` | Qt'siz giriş eşleyici: tuş adları (`KEY_PAUSE`), SELECT+START menü birleşimi, tek başına SELECT/START için 60 ms bekleme, odak kaybında tuşları bırakma |
| `src/retro_view.*` | Oyun karesini Qt Quick sahnesinde çizen öğe; tam sayı / en-boy / gerdirme ölçekleme |
| `qml/Main.qml` | Pencere ve 18 Aralık tasarımındaki oyun içi menünün ilk hâli |
| `qml/SystemsScreen.qml`, `qml/GamesScreen.qml` | Retro-Systems ve Retro-Games tasarımları |
| `qml/PauseOverlay.qml` | Retro-Pause tasarımı |
| `config/input.json` | Linux tuş adı (`KEY_…`) ya da evtest numarası → libretro tuşu (`~/.config/konsolos/retro/input.json` önceliklidir) |
| `tests/test_core.c` | Oyunsuz çalışan küçük test çekirdeği |
| `tests/host_test.cpp` | Barındırıcıyı Qt olmadan test çekirdeğiyle çalıştırır |
| `tests/audio_test.cpp` | Ses hattı testi |
| `tests/input_test.cpp` | Giriş eşleyici testi |
| `tests/session_test.cpp` | Oturum testi (offscreen): yuva kaydı, küçük resim, JSON, sürüm uyarısı, otomatik yuva, SRAM |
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
Tek başına SELECT ya da START oyuna 60 ms gecikmeyle gider. Pencere odağı kaybedince (kabukta Ctrl+Alt+H, Alt+Tab) basılı tuşlar bırakılır ve oyun duraklar. Cihazda Alt+SysRq kısayolları `system/sysctl/90-konsolos-sysrq.conf` ile kapatılır.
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

## Bu ortamda denenenler (x86_64, Qt 6.4.2)

- `host_test`: test çekirdeğiyle 120 kare, görüntü biçimi, A tuşu, çekirdek ayarı değişimi, durum kaydı/yükleme, SRAM yazımı geçti.
- Uygulama `offscreen` ile açıldı; oyun karesi 256x240'tan 3x tam sayı ölçekle çizildi, menü açıkken kare karartılmış olarak arkada kaldı.

## Bilinen eksikler (dokümandaki sıraya göre)

- Zamanlama sabit saatle; dikey eşitleme yok (ses, dinamik oran kontrolüyle bu saate uyuyor).
- `RETRO_HW_FRAME_BUFFER_VALID` / `SET_HW_RENDER` yok (GPU çekirdekleri çalışmaz).
- Tasarımdaki "Tüm oyunlarda ara" (Y) ve "Ayarlar" (START) ile Ayarlar ekranı henüz yok; oyun türü/yılı/oyuncu sayısı ve tarayıcıdan kapak yok (oyun listesi yalnızca sistem adını gösteriyor).
- Çekirdek ana iş parçacığında yükleniyor, emülasyon iş parçacığında çalışıyor;
  GPU çekirdekleri için ikisi aynı iş parçacığına alınmalı.
