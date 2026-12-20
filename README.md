# Konsolos

Konsolos, Raspberry Pi 5 tabanlı Waveshare **PocketTerm35** (3,5" 640×480 dokunmatik ekran, 67 tuşlu klavye, oyun tuşları) için açılıştan masaüstüne kadar uzanan yazılımdır:

| Katman | Ne | Nasıl |
|---|---|---|
| Açılış | `plymouth/pt35` | Plymouth script teması: terminal görünümlü logo, 16 parçalı ilerleme çubuğu, parola istemi, kapanış ekranı |
| Giriş | `greeter/` | greetd için Qt 6 QML giriş ekranı (`pt35-greeter`), kompozitörsüz, doğrudan KMS/DRM (EGLFS) üzerinde |
| Masaüstü | `shell/` | Qt Wayland Compositor ile yazılmış kabuk (`pt35-shell`): ana ekran, uygulama penceresi yönetimi, hızlı ayarlar, pt35-retro'yu tam ekran açma |
| Retro konsol | `retro/` | libretro çekirdeklerini yükleyen Qt 6 QML ön yüzü (`pt35-retro`), kabuktan ayrı süreç olarak açılır; ayrıntı: retro/README.md |
| Ortak | `common/` | Renkler, durum çubuğu, tuş ipucu çubuğu, sistem bilgisi (pil, sıcaklık, RAM, disk, ağ) |

Görünüm, PocketTerm35 için hazırlanan terminal ve retro konsol tasarımlarından geliyor: koyu zemin, amber vurgu, JetBrains Mono.

![Ana ekran](docs/img/kabuk-ana-ekran.png)

Açılış zinciri:

```
Pi ürün yazılımı → çekirdek (quiet splash) → Plymouth "pt35"
   → greetd (tty7) → pt35-greeter-session → pt35-greeter (EGLFS)
   → giriş → pt35-session → pt35-shell (EGLFS + Wayland kompozitör)
        → uygulamalar Wayland istemcisi olarak açılır (pt35-term, pt35-retro, Qt/GTK uygulamaları)
```

Ayrıntılar: [docs/mimari.md](docs/mimari.md). Cihaz ölçümleri: [docs/cihaz-kontrolleri.md](docs/cihaz-kontrolleri.md).

## Durum

İlk iskelet. Masaüstü Linux'ta (Xvfb) sınandı.

- Plymouth teması x11 çiziciyle açılış, mesaj, parola ve kapanış kiplerinde çalışıyor.
- Giriş ekranı sahte bir greetd sunucusuna karşı uçtan uca çalışıyor: yanlış parola reddediliyor, doğru parola ile `start_session` gönderilip ekran kapanıyor.
- Kabuk gerçek bir Wayland istemcisini (weston-terminal) açıp gösteriyor; kısayollar, hızlı ayarlar ve konsol ekranı çalışıyor.

Bilinen sınır: **foot** terminali Qt'nin Wayland kompozitörüyle açılmıyor (foot `wl_seat` sürüm 5 istiyor, Qt 6 kompozitörü sürüm 4 sunuyor). Şimdilik `pt35-term` qterminal'i, yoksa weston-terminal'i açıyor. Tasarımdaki sekmeli terminal için hedef, terminali kabuğun içine almak.

## Derleme

Gerekenler (Raspberry Pi OS Trixie / Debian 13 paket adları):

```sh
sudo apt install cmake ninja-build g++ pkg-config qt6-base-dev qt6-declarative-dev qt6-wayland-dev \
  qt6-multimedia-dev libspeexdsp-dev \
  qml6-module-qtquick qml6-module-qtquick-window qml6-module-qtquick-shapes \
  qml6-module-qtqml-workerscript qml6-module-qtwayland-compositor \
  fonts-jetbrains-mono fonts-inter imagemagick
cmake -S . -B build/cmake -G Ninja
cmake --build build/cmake
```

Katmanlar üç seçenekle yönetilir: `KONSOLOS_BUILD_GREETER`, `KONSOLOS_BUILD_SHELL`, `KONSOLOS_BUILD_RETRO` (üçü de varsayılan olarak açık). Retro testleri kök dizinden `ctest --test-dir build/cmake` ile çalışır.

Qt 6.4 ve üstüyle derlenir (Trixie Qt 6.8 ile gelir).

## Çeviri

Arayüzün kaynak dili Türkçedir: metinler kodun içinde Türkçe yazılır ve `qsTr()` / `tr()` ile işaretlenir. Çeviriler `i18n/<dil>.po` dosyalarında tutulur; Qt'nin `.ts` biçimi yalnızca ara çıktıdır.

Kodda metin değişince kataloğu yenileyin, sonra `.po` dosyalarını Poedit gibi bir gettext aracıyla düzenleyin:

```sh
scripts/i18n-guncelle.sh
```

Derleme `.po` dosyalarını `.qm`e çevirip programın içine gömer. Dil sistem yerelinden seçilir; denemek için `PT35_LANG` kullanılabilir:

```sh
PT35_LANG=en build/cmake/shell/pt35-shell
```

Ayrıntılar: [i18n/README.md](i18n/README.md).

## Masaüstünde deneme

```sh
# Plymouth teması (plymouth, plymouth-x11, plymouth-label, xvfb gerekir)
sudo -E scripts/test/plymouth-preview.sh --xvfb
sudo -E PREVIEW_MODES=shutdown scripts/test/plymouth-preview.sh --xvfb

# Giriş ekranı, sahte greetd ile (xvfb, xdotool gerekir)
scripts/test/greeter-test.sh

# Kabuk, weston-terminal ya da qterminal ile
scripts/test/shell-test.sh
```

Ekran görüntüleri `build/preview/` altına düşer. Pencerede elle denemek için:

```sh
tools/mock-greetd.py /tmp/greetd.sock --user pi:parola &
GREETD_SOCK=/tmp/greetd.sock build/cmake/greeter/pt35-greeter --window

PATH="$PWD/system/bin:$PATH" build/cmake/shell/pt35-shell --window
```

## Cihaza kurulum

PocketTerm35'te:

```sh
sudo scripts/install.sh --dry-run   # ne yapacağını gösterir
sudo scripts/install.sh             # paketler + derleme + dosyalar; ekran yöneticisine dokunmaz
sudo scripts/install.sh --enable --no-deps --only greeter    # kalıcı yap
```

Betik `cmdline.txt`, `config.txt` ve `/etc/greetd/config.toml` dosyalarının yedeğini `/var/backups/pt35/` altına alır.

## Uygulama listesi

Ana ekrandaki kutular `apps.json` dosyasından gelir. Arama sırası: `$PT35_APPS`, `~/.config/pt35/apps.json`, `/etc/pt35/apps.json`, `/usr/share/pt35/apps.json`. Örnek: [shell/data/apps.json](shell/data/apps.json). `command` alanı `sh -c "exec …"` ile çalışır; açılan pencere, sürecin kimliği üzerinden kutuya bağlanır.

## Dizinler

```
plymouth/        Plymouth teması ve görsellerini üreten betik
greeter/         greetd giriş ekranı (C++ greetd IPC istemcisi + QML)
shell/           Wayland kompozitör kabuğu (QML) ve uygulama başlatıcı
common/          ortak QML modülü (PT35) ve SystemInfo
system/          greetd, systemd, tmpfiles, EGLFS ayarları, oturum ve yardımcı betikler
scripts/         kurulum, kaldırma, DRM kartı bulma, masaüstü testleri
tools/           mock-greetd.py
docs/            mimari, cihaz ölçümleri, ekran görüntüleri
```
