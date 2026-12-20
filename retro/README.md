# pt35-retro iskeleti

PocketTerm35 için libretro ön yüzünün ilk hâli. Mimari dokümanındaki
MVP adımlarından 2 ve 3'ün başlangıcı: çekirdek yükleme, yazılım
çekirdeklerinin görüntüsü, giriş eşlemesi, durum kaydı, pil kaydı ve
oyun içi menünün QML iskeleti. Ses çıkışı, dikey eşitlemeye kilitli
zamanlama ve GPU çekirdekleri henüz yok.

## Dosyalar

| Dosya | Ne yapıyor |
| --- | --- |
| `src/core_host.*` | Qt'siz çekirdek barındırıcı: `dlopen`, `retro_*` çağrıları, ortam istekleri, üçlü görüntü tamponu, ses halka tamponu, SRAM ve durum kaydı |
| `src/session.*` | Emülasyon iş parçacığı, duraklatma, kaydet/yükle, SELECT+START menü tuşu, `input.json` |
| `src/retro_view.*` | Oyun karesini Qt Quick sahnesinde çizen öğe; tam sayı / en-boy / gerdirme ölçekleme |
| `qml/Main.qml`, `qml/PauseOverlay.qml` | Pencere ve 18 Aralık tasarımındaki oyun içi menünün ilk hâli |
| `config/input.json` | Linux tuş kodu → libretro tuşu |
| `tests/test_core.c` | Oyunsuz çalışan küçük test çekirdeği |
| `tests/host_test.cpp` | Barındırıcıyı Qt olmadan test çekirdeğiyle çalıştırır |
| `third_party/libretro/libretro.h` | libretro-common deposundaki başlık (MIT) |

## Derleme

Qt 6.4 ve sonrası (Raspberry Pi OS Bookworm 6.4.2 getiriyor).

```sh
sudo apt install cmake g++ qt6-base-dev qt6-declarative-dev \
  qml6-module-qtquick qml6-module-qtquick-window qml6-module-qtquick-layouts \
  qml6-module-qtqml-workerscript
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4
ctest --test-dir build --output-on-failure
```

## Çalıştırma

```sh
# Kabuğun içinden (Wayland istemcisi olarak)
./build/pt35-retro /yol/fceumm_libretro.so ~/Oyunlar/nes/oyun.nes

# Tek başına, kabuk olmadan
./build/pt35-retro -platform eglfs /yol/fceumm_libretro.so ~/Oyunlar/nes/oyun.nes

# Test çekirdeğiyle, ekransız; 1,5 sn sonra görüntü alıp çıkar
QT_QPA_PLATFORM=offscreen PT35_SHOT=/tmp/oyun.png ./build/pt35-retro ./build/pt35_test_libretro.so
QT_QPA_PLATFORM=offscreen PT35_SHOT=/tmp/menu.png PT35_SHOT_MENU=1 ./build/pt35-retro ./build/pt35_test_libretro.so
```

SELECT + START menüyü açar. Menüde ok tuşları ve Enter; sağ/sol yuva seçer.
`PT35_SCANCODE_OFFSET` Qt'nin tuş kodu kaydırmasını ezer (Wayland'de 8, EGLFS'te 0 varsayılıyor).

## Bu ortamda denenenler (x86_64, Qt 6.4.2)

- `host_test`: test çekirdeğiyle 120 kare, görüntü biçimi, A tuşu, çekirdek ayarı değişimi, durum kaydı/yükleme, SRAM yazımı geçti.
- Uygulama `offscreen` ile açıldı; oyun karesi 256x240'tan 3x tam sayı ölçekle çizildi, menü açıkken kare karartılmış olarak arkada kaldı.

## Bilinen eksikler (dokümandaki sıraya göre)

- Zamanlama sabit saatle; dikey eşitleme ve dinamik oran kontrolü yok.
- `RETRO_HW_FRAME_BUFFER_VALID` / `SET_HW_RENDER` yok (GPU çekirdekleri çalışmaz).
- `SET_CORE_OPTIONS_V2` yok; yalnızca eski `SET_VARIABLES`.
- Yuva küçük resimleri ve JSON üst verisi, ekran görüntüsü, oyun listesi yok.
- Tek başına SELECT/START için 60 ms bekleme yok.
- Çekirdek ana iş parçacığında yükleniyor, emülasyon iş parçacığında çalışıyor;
  GPU çekirdekleri için ikisi aynı iş parçacığına alınmalı.
