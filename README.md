# Konsolos

Konsolos, Raspberry Pi 5 tabanlı Waveshare **PocketTerm35** (3,5" 640×480 dokunmatik ekran, 67 tuşlu klavye, oyun tuşları) için açılıştan masaüstüne kadar uzanan yazılımdır:

| Katman | Ne | Nasıl |
|---|---|---|
| Açılış | `plymouth/konsolos` | Plymouth script teması: terminal görünümlü logo, 16 parçalı ilerleme çubuğu, parola istemi, kapanış ekranı |
| Giriş | `greeter/` | greetd için Qt 6 QML giriş ekranı (`konsolos-greeter`), kompozitörsüz, doğrudan KMS/DRM (EGLFS) üzerinde |
| Masaüstü | `shell/` | Qt Wayland Compositor ile yazılmış kabuk (`konsolos-shell`): ana ekran, uygulama penceresi yönetimi, hızlı ayarlar, konsolos-retro'yu tam ekran açma |
| Kabuk içi uygulamalar | `term/`, `ssh/`, `files/`, `sysmon/`, `network/` | `Konsolos.Terminal`, `Konsolos.Ssh`, `Konsolos.Files`, `Konsolos.System`, `Konsolos.Network` QML modülleri; `AppHost` kaydeder, kabuk `Loader` ile açar |
| Retro konsol | `retro/` | libretro çekirdeklerini yükleyen Qt 6 QML ön yüzü (`konsolos-retro`), kabuktan ayrı süreç olarak açılır; ayrıntı: retro/README.md |
| Ortak | `common/` | Renkler, durum çubuğu, tuş ipucu çubuğu, sistem bilgisi (pil, sıcaklık, RAM, disk, ağ) |

## Nereden başlamalı?

| | |
|---|---|
| **Cihazı kullanacağım** | [Kullanım kılavuzu](docs/kilavuz.md): açılış, giriş, retro konsol |
| **Cihaza kuracağım** | [Cihaza kurulum](#cihaza-kurulum) |
| **Kodla ilgileneceğim** | [Derleme](#derleme), [mimari](docs/mimari.md), [cihaz ölçümleri](docs/cihaz-kontrolleri.md) |

Görünüm, PocketTerm35 için hazırlanan terminal ve retro konsol tasarımlarından geliyor: koyu zemin, amber vurgu, JetBrains Mono.

![Ana ekran](docs/img/kilavuz/ana-ekran.png)

Açılış zinciri:

```
Pi ürün yazılımı → çekirdek (quiet splash) → Plymouth "konsolos"
   → greetd (tty7) → konsolos-greeter-session → konsolos-greeter (EGLFS)
   → giriş → konsolos-session → konsolos-shell (EGLFS + Wayland kompozitör)
        → kabuk içi uygulamalar Loader ile, dış uygulamalar Wayland istemcisi olarak açılır
          (konsolos-retro, harici Qt/GTK uygulamaları, gerekirse konsolos-term)
```

Ayrıntılar: [docs/mimari.md](docs/mimari.md). Cihaz ölçümleri: [docs/cihaz-kontrolleri.md](docs/cihaz-kontrolleri.md).

## Durum

Masaüstünde (Xvfb) sınandı; cihazda `konsolos-retro` ve `konsolos-shell` çalıştırıldı.

- Plymouth teması x11 çiziciyle açılış, mesaj, parola ve kapanış kiplerinde çalışıyor.
- Giriş ekranı sahte bir greetd sunucusuna karşı uçtan uca çalışıyor: yanlış parola reddediliyor, doğru parola ile `start_session` gönderilip ekran kapanıyor.
- Kabuk gerçek bir Wayland istemcisini (weston-terminal) açıp gösteriyor; kısayollar, hızlı ayarlar ve konsol ekranı çalışıyor.
- Kabuk içi uygulamalar hazır: Terminal (libvterm + PTY), SSH, Dosyalar, Sistem ve Ağ; her modülün çekirdek kütüphanesi ve testleri var, testler kök `ctest` ile çalışıyor.

Bilinen sınır: **foot** terminali Qt'nin Wayland kompozitörüyle açılmıyor (foot `wl_seat` sürüm 5 istiyor, Qt 6 kompozitörü sürüm 4 sunuyor). Terminal artık kabuğun içinde çalıştığı için günlük kullanım etkilenmiyor; `konsolos-term` yalnızca modül derlenmediğinde yedek.

## Bilinen sınırlar

- Servis başlatma/durdurma ve açılışta etkinleştirme polkit kuralı gerektiriyor; kural yoksa Sistem uygulaması açık hata gösteriyor.
- "Ekranı kapat" yalnızca siyah bir katman; `/sys/class/backlight` olmadığından gerçek DPMS değil.
- `tracepath`, `iperf3`, `tailscale` ve `sshfs` cihazda kurulu değil; Ağ ve Dosyalar uygulamaları bunu "kurulu değil" olarak gösteriyor.
- Panel yalnızca 75 Hz sunuyor; 60 Hz oyunlar için kare hızı eşlemesi henüz yok.

## Derleme

Gerekenler (Raspberry Pi OS Trixie / Debian 13 paket adları):

```sh
sudo apt install cmake ninja-build g++ pkg-config qt6-base-dev qt6-declarative-dev qt6-wayland-dev \
  qt6-multimedia-dev libspeexdsp-dev libvterm-dev \
  qml6-module-qtquick qml6-module-qtquick-window qml6-module-qtquick-shapes \
  qml6-module-qtqml-workerscript qml6-module-qtwayland-compositor \
  fonts-jetbrains-mono fonts-inter imagemagick
cmake -S . -B build/cmake -G Ninja
cmake --build build/cmake
```

Katmanlar `KONSOLOS_BUILD_GREETER`, `KONSOLOS_BUILD_SHELL`, `KONSOLOS_BUILD_RETRO`, `KONSOLOS_BUILD_TERM`, `KONSOLOS_BUILD_SYSMON`, `KONSOLOS_BUILD_SSH`, `KONSOLOS_BUILD_NETWORK` ve `KONSOLOS_BUILD_FILES` seçenekleriyle yönetilir (hepsi varsayılan olarak açık). Testler kök dizinden `ctest --test-dir build/cmake` ile çalışır.

Qt 6.4 ve üstüyle derlenir (Trixie Qt 6.8 ile gelir).

## Çeviri

Arayüzün kaynak dili Türkçedir: metinler kodun içinde Türkçe yazılır ve `qsTr()` / `tr()` ile işaretlenir. Çeviriler `i18n/<dil>.po` dosyalarında tutulur; Qt'nin `.ts` biçimi yalnızca ara çıktıdır.

Kodda metin değişince kataloğu yenileyin, sonra `.po` dosyalarını Poedit gibi bir gettext aracıyla düzenleyin:

```sh
scripts/i18n-guncelle.sh
```

Betik bütün modüllerin `src/` ve `qml/` dizinlerini tarar.

Derleme `.po` dosyalarını `.qm`e çevirip programın içine gömer. Dil sistem yerelinden seçilir; denemek için `KONSOLOS_LANG` kullanılabilir:

```sh
KONSOLOS_LANG=en build/cmake/shell/konsolos-shell
```

Ayrıntılar: [i18n/README.md](i18n/README.md).

## Masaüstünde deneme

```sh
# Plymouth teması (plymouth, plymouth-x11, plymouth-label, xvfb gerekir)
sudo -E scripts/test/plymouth-preview.sh --xvfb
sudo -E PREVIEW_MODES=shutdown scripts/test/plymouth-preview.sh --xvfb

# Giriş ekranı, sahte greetd ile (xvfb, xdotool gerekir)
scripts/test/greeter-test.sh

# Kabuk ve kabuk içi uygulamalar
scripts/test/shell-test.sh

# Emülatör kurulum betiği (internetsiz, geçici ev dizininde; gcc, curl, unzip gerekir)
scripts/test/emulator-test.sh
```

Ekran görüntüleri `build/preview/` altına düşer. Pencerede elle denemek için:

```sh
tools/mock-greetd.py /tmp/greetd.sock --user pi:parola &
GREETD_SOCK=/tmp/greetd.sock build/cmake/greeter/konsolos-greeter --window

PATH="$PWD/system/bin:$PATH" build/cmake/shell/konsolos-shell --window
```

## Cihaza kurulum

PocketTerm35'te:

```sh
sudo scripts/install.sh --dry-run   # ne yapacağını gösterir
sudo scripts/install.sh             # paketler + derleme + dosyalar; ekran yöneticisine dokunmaz
sudo scripts/install.sh --enable --no-deps --only greeter    # kalıcı yap
```

Betik `cmdline.txt`, `config.txt` ve `/etc/greetd/config.toml` dosyalarının yedeğini `/var/backups/konsolos/` altına alır.

## Uygulama listesi

Ana ekrandaki kutular `AppHost` kayıt defterinden gelir: Ana ekran, Terminal, SSH, Dosyalar, Sistem, Ağ ve Konsol. Terminal, SSH, Dosyalar, Sistem ve Ağ kabuğun içinde QML modülü olarak açılır (`term/`, `ssh/`, `files/`, `sysmon/`, `network/` → `Konsolos.Terminal`, `Konsolos.Ssh`, `Konsolos.Files`, `Konsolos.System`, `Konsolos.Network`); her modülün bir çekirdek kütüphanesi, QML modülü ve testleri var. Modül derlenmemişse kutu `konsolos-term` ile yedek komuta düşer. Konsol `konsolos-retro` sürecini başlatır; dış komutlar `sh -c "exec …"` ile çalışır ve açılan pencere süreç kimliğiyle kutuya bağlanır.

Kabuk içi uygulamaların kabuğa sunduğu yüzey:

- `openMenu()`: START; uygulamanın menüsünü açar ya da kapatır.
- `prevSection()` / `nextSection()`: L/R; bölüm ya da sekme değiştirir.
- `back()`: B; açık paneli kapatır, işlediyse `true` döner.
- `hints`: ipucu listesi (`{ key, label, trailing }`).
- `statusText`: kutunun alt yazısı; `active`: uygulama önde mi.
- Metin öğeleri `acceptsText` ile odakta metin olduklarını bildirir; A/B/L/R yalnızca metin odağı yokken kısayol olur.

SSH uygulaması sunucuları OpenSSH sözdizimiyle `~/.ssh/config.d/konsolos.conf` dosyasına yazar; `~/.ssh/config` dosyasının başına yalnızca bir kez `Include config.d/*` satırı eklenir, geri kalanına dokunulmaz. Gruplar ve son kullanımlar `ssh.json` dosyasında tutulur.

## Dizinler

```
plymouth/        Plymouth teması ve görsellerini üreten betik
greeter/         greetd giriş ekranı (C++ greetd IPC istemcisi + QML)
shell/           Wayland kompozitör kabuğu (QML), AppHost kayıt defteri, giriş yönlendirici
term/            Konsolos.Terminal: libvterm + PTY terminali, sekmeler, görünüm paneli
ssh/             Konsolos.Ssh: kayıtlı sunucular, config.d ve ssh.json
files/           Konsolos.Files: dizin modeli, dosya işlemleri, UDisks2 sürücüleri
sysmon/          Konsolos.System: /proc okuyucuları, işlem modeli, SystemStats
network/         Konsolos.Network: NetworkManager, araçlar, Tailscale durumu
retro/           libretro ön yüzü (konsolos-retro)
common/          ortak QML modülü (Konsolos.Common) ve SystemInfo
system/          greetd, systemd, tmpfiles, EGLFS ayarları, oturum betikleri, konsolos-emulator
scripts/         kurulum, kaldırma, DRM kartı bulma, masaüstü testleri
tools/           mock-greetd.py
docs/            kullanım kılavuzu, mimari, cihaz ölçümleri, ekran görüntüleri
```
