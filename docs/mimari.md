# Mimari

## 1. Açılış: Plymouth

- Tema türü `script`. Görseller `plymouth/make-assets.sh` ile ImageMagick'ten üretilir, yazılar `plymouth-label` eklentisiyle (Pango) çizilir.
- Kipler: `boot` (ilerleme çubuğu), `shutdown` / `reboot` (dolu çubuk + metin), `updates` / `system-upgrade` (yüzde), parola ve soru istemleri.
- Ekran: Pi 5'te ekranı `vc4` DRM sürücüsü sürer; PocketTerm35'in DPI paneli Waveshare'in `waveshare-35dpi-5b` katmanıyla tanımlanır. Plymouth `drm` çizicisiyle bu karta çizer.
- Çekirdek satırı: `quiet splash plymouth.ignore-serial-consoles logo.nologo vt.global_cursor_default=0`.
- `config.txt`: `disable_splash=1` ile ürün yazılımının gökkuşağı ekranı kapatılır.
- Raspberry Pi OS initramfs kullanıyorsa Plymouth initramfs içinden başlar; `update-initramfs -u` gerekir.

Daha erken görüntü için ikinci bir yol: Raspberry Pi'nin `rpi-splash-screen-support` paketi, çekirdeğin `fullscreen_logo` özelliğiyle tek bir TGA görselini çok erken gösterebiliyor. Plymouth'un yerine değil, önüne konabilir.

## 2. Giriş: greetd + pt35-greeter

- greetd küçük bir giriş servisi; asıl ekranı "greeter" adı verilen ayrı bir program çizer. Aralarındaki protokol, yerel bayt sırasında 32 bit uzunluk + JSON (`greetd-ipc(7)`).
- `pt35-greeter` bir Qt Quick uygulaması. Kompozitör gerekmez, EGLFS ile doğrudan KMS/DRM'e çizer. greetd onu `_greetd` kullanıcısıyla, `greetd-greeter` PAM servisi üzerinden açar; logind bu oturuma ekran ve girdi aygıtı erişimi verir. Yedek olarak `_greetd` video/render/input gruplarına eklenir.
- Akış: `create_session` → PAM `secret` sorusuna parola → `success` → `start_session ["/usr/bin/pt35-session"]` → `success` → greeter kapanır → greetd oturumu başlatır.
- PAM görünür bir soru sorarsa (ör. tek kullanımlık kod) kutu soru kipine geçer.
- Son kullanıcı `/var/lib/pt35-greeter/last-user` dosyasında tutulur.
- Plymouth'tan geçiş: `greetd.service` zaten `plymouth-quit-wait.service`'ten sonra başlıyor; ek olarak `plymouth quit --retain-splash` ile son kare ekranda bırakılır.

Neden LightDM/SDDM değil: Raspberry Pi OS'un LightDM'i X11 ya da labwc üzerinden pi-greeter (GTK) çalıştırıyor; QML ile özelleştirmek için ikinci bir yığın gerekir. SDDM QML temalarını destekliyor ama Wayland giriş ekranı için kendi kompozitörünü (kwin/weston) de getiriyor ve 640x480'lik bir el cihazı için ağır. greetd + kendi greeter'ı, kabukla aynı kodu ve aynı görünümü paylaşıyor.

## 3. Masaüstü: pt35-shell

- Qt Wayland Compositor (QML) ile yazılmış bir kompozitör. EGLFS ile ekranı doğrudan sürer, `pt35-0` adında bir Wayland soketi açar.
- `xdg-shell` pencereleri durum çubuğunun altına tam boy yerleştirilir (`sendMaximized`). Çerçeveyi kabuğun çizdiği bildirilir (`xdg-decoration`).
- Ana ekran tasarımdaki 3×2 kutu düzeni; kutular `apps.json`'dan gelir. Uygulama `sh -c "exec …"` ile açılır, Wayland istemcisinin süreç kimliği (`WaylandClient.processId`) ile hangi kutudan açıldığı bulunur.
- Kısayollar `Shortcut` ile kabukta yakalanır; uygulamaya giden tuşlardan önce gelir. START ve SELECT yalnızca ana ekranda kabuğa aittir, uygulamadayken (oyunlar dahil) uygulamaya gider.
- Hızlı ayarlar: pil, ağ, sıcaklık, RAM, disk; oturumu kapat / yeniden başlat / kapat.
- Konsol modu: SELECT ve "Retro konsol" kutusu pt35-retro'yu açar ya da öne getirir. pt35-retro tam ekran (640x480) açılır, öndeyken kabuğun durum çubuğu gizlenir. Çökerse kutuda "çöktü" yazar.

### Bilinen sınır: protokol sürümleri

Qt'nin kompozitörü `wl_seat`'i sürüm 4, `wl_data_device_manager`'ı sürüm 1 ile sunuyor (Qt 6.10 kaynağında da `wl_seat` 4). **foot** en az `wl_seat` 5 ve `wl_data_device_manager` 3 istediği için açılmıyor. Qt ve GTK uygulamaları, weston-terminal ve Qt kompozitörlerine göre yazılmış istemciler çalışıyor. Seçenekler:

1. Terminali kabuğun içine almak (öneri): tasarımdaki sekmeli terminal ve 80×24 düzeni böyle tam yapılır. Yol: libvterm ya da QMLTermWidget tabanlı bir QML terminal bileşeni.
2. Qt tabanlı ayrı terminal (qterminal) istemci olarak: bugün çalışan yol, `pt35-term` bunu kullanıyor.
3. Kompozitörü wlroots tabanlı (labwc/cage) yapıp kabuğu onun üstünde istemci olarak çalıştırmak: tüm istemciler çalışır ama pencere yönetimi ve tuş yakalama kabuğun elinden çıkar.

## Ekran ayarı (EGLFS)

`/etc/pt35/eglfs-kms.json`, kurulum sırasında `scripts/pt35-find-drm.sh` ile bulunan karta göre yazılır. Pi 5'te `v3d` (yalnızca çizim) ve `vc4` (ekran) ayrı DRM kartlarıdır, numaraları sabit değildir. Bağlayıcı adı Qt'de `DPI1` olarak beklenir; HDMI çıkışları kapalıdır.
