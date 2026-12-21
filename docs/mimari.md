# Mimari

## 1. Açılış: Plymouth

- Tema türü `script`. Görseller `plymouth/make-assets.sh` ile ImageMagick'ten üretilir, yazılar `plymouth-label` eklentisiyle (Pango) çizilir.
- Kipler: `boot` (ilerleme çubuğu), `shutdown` / `reboot` (dolu çubuk + metin), `updates` / `system-upgrade` (yüzde), parola ve soru istemleri.
- Ekran: Pi 5'te ekranı `vc4` DRM sürücüsü sürer; PocketTerm35'in DPI paneli Waveshare'in `waveshare-35dpi-5b` katmanıyla tanımlanır. Plymouth `drm` çizicisiyle bu karta çizer.
- Çekirdek satırı: `quiet splash plymouth.ignore-serial-consoles logo.nologo vt.global_cursor_default=0`.
- `config.txt`: `disable_splash=1` ile ürün yazılımının gökkuşağı ekranı kapatılır.
- Raspberry Pi OS initramfs kullanıyorsa Plymouth initramfs içinden başlar; `update-initramfs -u` gerekir.

Daha erken görüntü için ikinci bir yol: Raspberry Pi'nin `rpi-splash-screen-support` paketi, çekirdeğin `fullscreen_logo` özelliğiyle tek bir TGA görselini çok erken gösterebiliyor. Plymouth'un yerine değil, önüne konabilir.

## 2. Giriş: greetd + konsolos-greeter

- greetd küçük bir giriş servisi; asıl ekranı "greeter" adı verilen ayrı bir program çizer. Aralarındaki protokol, yerel bayt sırasında 32 bit uzunluk + JSON (`greetd-ipc(7)`).
- `konsolos-greeter` bir Qt Quick uygulaması. Kompozitör gerekmez, EGLFS ile doğrudan KMS/DRM'e çizer. greetd onu `_greetd` kullanıcısıyla, `greetd-greeter` PAM servisi üzerinden açar; logind bu oturuma ekran ve girdi aygıtı erişimi verir. Yedek olarak `_greetd` video/render/input gruplarına eklenir.
- Akış: `create_session` → PAM `secret` sorusuna parola → `success` → `start_session ["/usr/bin/konsolos-session"]` → `success` → greeter kapanır → greetd oturumu başlatır.
- PAM görünür bir soru sorarsa (ör. tek kullanımlık kod) kutu soru kipine geçer.
- Son kullanıcı `/var/lib/konsolos-greeter/last-user` dosyasında tutulur.
- Plymouth'tan geçiş: `greetd.service` zaten `plymouth-quit-wait.service`'ten sonra başlıyor; ek olarak `plymouth quit --retain-splash` ile son kare ekranda bırakılır.

Neden LightDM/SDDM değil: Raspberry Pi OS'un LightDM'i X11 ya da labwc üzerinden pi-greeter (GTK) çalıştırıyor; QML ile özelleştirmek için ikinci bir yığın gerekir. SDDM QML temalarını destekliyor ama Wayland giriş ekranı için kendi kompozitörünü (kwin/weston) de getiriyor ve 640x480'lik bir el cihazı için ağır. greetd + kendi greeter'ı, kabukla aynı kodu ve aynı görünümü paylaşıyor.

## 3. Masaüstü: konsolos-shell

- Qt Wayland Compositor (QML) ile yazılmış bir kompozitör. EGLFS ile ekranı doğrudan sürer, `konsolos-0` adında bir Wayland soketi açar.
- `xdg-shell` pencereleri durum çubuğunun altına tam boy yerleştirilir (`sendMaximized`). Çerçeveyi kabuğun çizdiği bildirilir (`xdg-decoration`).
- Ana ekran tasarımdaki 3×2 kutu düzeni; kutular `AppHost` kayıt defterinden gelir: Ana ekran, Terminal, SSH, Dosyalar, Sistem, Ağ ve Konsol. Dış komutlar `sh -c "exec …"` ile açılır, Wayland istemcisinin süreç kimliği (`WaylandClient.processId`) ile hangi kutudan açıldığı bulunur.
- Kabuk içi uygulamalar `Loader` ile açık tutulur. `AppHost` her kutuya numara, başlık, renk, durum yazısı ve sekme listesi verir; uygulamanın `statusText` değeri kutunun alt yazısını günceller.
- Girdi `InputRouter` ile yönlendirilir. SELECT kısa basış geçiş paneli, iki kez son uygulama, basılı tutma ana ekran; konsolda kısa SELECT ve SELECT+START oyuna gider. START öndeki uygulamanın menüsü, ana ekranda hızlı ayarlar. A/B/L/R yalnızca metin odağı yokken onay/geri/önceki-sonraki bölüm olur; dış pencereler (terminal, konsol) harf tuşlarını olduğu gibi alır.
- Klavye: Ctrl+Shift+Space geçiş paneli, Ctrl+Shift+0…6 doğrudan uygulama, Alt+Tab pencereler arası, Ctrl+Alt+Q öndeki pencereyi kapat, Meta+L kilit. Tek başına Super tuşu yok.
- Hızlı ayarlar: pil, ağ, sıcaklık, RAM, disk; oturumu kapat / yeniden başlat / kapat.
- Konsol modu: Konsol kutusu konsolos-retro'yu açar ya da öne getirir. konsolos-retro tam ekran (640x480) açılır, öndeyken kabuğun durum çubuğu gizlenir. Çökerse kutuda "çöktü" yazar.

### Kabuk içi uygulamalar

Beş uygulama kabuğun içinde QML modülü olarak çalışır; her birinin çekirdek kütüphanesi, QML modülü ve testleri vardır. Testler kök dizinden `ctest --test-dir build/cmake` ile koşar. Modüller `term/`, `ssh/`, `files/`, `sysmon/` ve `network/` altında; `AppHost` bunları kaydeder.

| Dizin | Modül | Arka uç | Kapsam |
|---|---|---|---|
| `term/` | `Konsolos.Terminal` | `konsolosterm`: libvterm + PTY | sekmeler, durum satırı, tuş çubuğu, görünüm paneli, ScrollLock oyun tuşu kipi |
| `ssh/` | `Konsolos.Ssh` | config.d ve ssh.json, erişilebilirlik | kayıtlı sunucular, gruplar, gecikme, terminale bağlanma |
| `files/` | `Konsolos.Files` | DirModel, FileOps, Drives (UDisks2) | klasörler önde, git durumu, önizleme, kopyala/taşı/çöp/sıkıştır |
| `sysmon/` | `Konsolos.System` | `konsolossysmon_core` | /proc okuyucuları, SystemStats, ProcessModel; servisler, güç, güncellemeler |
| `network/` | `Konsolos.Network` | NMClient, araçlar, Tailscale | Wi-Fi, kablo, Bluetooth durumu, VPN, ping/DNS/tracepath/iperf3/ss |

- Uygulamalar kabuğa `openMenu()`, `prevSection()`, `nextSection()`, `back()`, `hints`, `statusText` ve `active` sunar; metin öğeleri `acceptsText` bildirir. A/B/L/R yalnızca metin odağı yokken kabuk kısayolu olur.
- Modüller isteğe bağlıdır (`KONSOLOS_BUILD_TERM`, `KONSOLOS_BUILD_SSH`, `KONSOLOS_BUILD_FILES`, `KONSOLOS_BUILD_SYSMON`, `KONSOLOS_BUILD_NETWORK`). Kapalıysa `AppHost` ilgili kutuyu `konsolos-term` yedek komutuna düşürür.
- SSH: kayıtlı sunucular `~/.ssh/config.d/konsolos.conf` dosyasına OpenSSH sözdizimiyle yazılır; `~/.ssh/config` başına yalnızca bir kez `Include config.d/*` eklenir, geri kalanına dokunulmaz. Gruplar ve son kullanımlar `ssh.json` dosyasında. Erişilebilirlik 1 sn zaman aşımlı TCP denemesiyle ölçülür (ProxyJump'lı sunucular atlanır).
- Sistem: servisler systemd D-Bus'tan eşzamansız okunur; başlat/durdur ve açılışta etkinleştirme polkit yetkisi ister, yetki yoksa açık hata gösterilir. "Ekranı kapat" `/sys/class/backlight` olmadığından yalnızca siyah bir katman. Güncellemeler bekleyen paketleri gösterir; Güncelle `sudo apt full-upgrade` çalıştırır.
- Ağ: `tracepath`, `iperf3` ve `tailscale` kurulu değilse araç "kurulu değil" olarak işaretlenir. Bluetooth yalnızca bağdaştırıcı durumunu gösterir.
- Dosyalar: sürücüler UDisks2'den okunur, bağlama/ayırma/çıkarma eşzamansızdır. `sshfs` kurulu olmadığından Ağ bölümü yalnızca bunu söyler.
- Terminal: son sekme kapanınca ana ekrana dönülür; komutla açılmış ya da hata koduyla biten sekme kapanmaz, çıkış kodu gösterilir, Enter kapatır, R yeniden başlatır. ScrollLock oyun tuşu kipini açar: kapalıyken terminal metin alanıdır, açıkken A Enter, B geri, L/R sekme.

### Bilinen sınır: harici istemciler

Qt'nin kompozitörü `wl_seat` sürüm 4, `wl_data_device_manager` sürüm 1 ile sunuyor (Qt 6.10 kaynağında da `wl_seat` 4). **foot** en az `wl_seat` 5 ve `wl_data_device_manager` 3 istediği için açılmıyor; Qt ve GTK uygulamaları, weston-terminal ve Qt kompozitörlerine göre yazılmış istemciler çalışıyor. Terminal kabuğun içinde (`Konsolos.Terminal`) çalıştığı için bu günlük kullanımı etkilemiyor; `konsolos-term` yalnızca modül derlenmediğinde yedek. Tüm harici istemciler gerekirse kompozitör wlroots tabanlı (labwc/cage) yapılabilir; ama pencere yönetimi ve tuş yakalama kabuğun elinden çıkar.

## Ekran ayarı (EGLFS)

`/etc/konsolos/eglfs-kms.json`, kurulum sırasında `scripts/konsolos-find-drm.sh` ile bulunan karta göre yazılır. Pi 5'te `v3d` (yalnızca çizim) ve `vc4` (ekran) ayrı DRM kartlarıdır, numaraları sabit değildir. Bağlayıcı adı cihaza göre değişir; kurulum betiği bağlı konektörü bulup JSON'a yazar (bu cihazda HDMI-A-1, Qt'de HDMI1).
