<h1 align="center">Konsolos</h1>

<p align="center">
  <b>Cebe sığan bir Linux bilgisayarı için baştan yazılmış arayüz.</b><br>
  Raspberry Pi 5 tabanlı Waveshare PocketTerm35 için: açılış ekranından oyunlara kadar.
</p>

<p align="center">
  <img src="docs/tr/img/home.png" width="640" alt="Konsolos ana ekranı">
</p>

<p align="center">
  <a href="docs/tr/user-guide.md">Kullanım kılavuzu</a> ·
  <a href="docs/tr/installation.md">Kurulum</a> ·
  <a href="docs/tr/emulators.md">Oyunlar</a> ·
  <a href="docs/app-development.md">Uygulama yazmak</a> ·
  <a href="docs/development.md">Geliştirme</a> ·
  <a href="README.md">English</a>
</p>

---

PocketTerm35'in 3,5 inçlik 640×480 dokunmatik ekranı, 67 tuşlu klavyesi ve oyun tuşları var. Masaüstü Linux bu ekrana sığmıyor; Konsolos onun yerine bu boyuta ve bu tuşlara göre yapılmış bir arayüz koyuyor. Ekranın altındaki çubuk her an hangi tuşun ne yaptığını söyler.

## Neler var

| | |
|---|---|
| <img src="docs/tr/img/terminal.png" width="400" alt="Terminal"> | **Terminal**: sekmeler, oyun tuşu kipi, yazı tipi ve renk temaları. Kopan SSH oturumunu aynı sekmede yeniden bağlar. |
| <img src="docs/tr/img/katip.png" width="400" alt="Katip"> | **Kâtip**: cihazın üzerinde çalışan küçük bir dil modeli. Son hatayı açıklar, komut önerir; komutu kendisi çalıştırmaz. |
| <img src="docs/tr/img/files.png" width="400" alt="Files"> | **Dosyalar**: USB bellekler, çöp kutusu, Git durumu, SSH sunucularını yerel klasör gibi açma. |
| <img src="docs/tr/img/kadran.png" width="400" alt="Kadran"> | **Kadran**: MPD tabanlı müzik çalar, internet radyosu, podcast; bölümleri ve altyazıları olan video oynatıcı. |
| <img src="docs/tr/img/retro-games.png" width="400" alt="Retro console"> | **Retro konsol**: NES'ten PlayStation, Nintendo 64, Dreamcast ve PSP'ye libretro ön yüzü; anlık kayıt ve 75 Hz panele kare eşleme. |
| <img src="docs/tr/img/pins.png" width="400" alt="Pins"> | **Pinler**: GPIO başlığı canlı. Pin izleme, çıkış sürme, I2C taraması. |
| <img src="docs/tr/img/network.png" width="400" alt="Network"> | **Ağ**: Wi-Fi, Bluetooth eşleştirme, ping, DNS, açık portlar, Tailscale. |
| <img src="docs/tr/img/apps.png" width="400" alt="Apps"> | **Uygulamalar**: QML ile yazılmış topluluk uygulamaları; her birinin izin ekranı ve kendi süreci var. |

Ayrıca Plymouth açılış teması, greetd giriş ekranı, kilit ekranı, SSH sunucu listesi, sistem izleyici ve bildirimler var. Arayüz İngilizce ve Türkçedir.

## Nasıl çalışır

```
Pi ürün yazılımı → çekirdek → Plymouth "konsolos"
   → greetd → konsolos-greeter (EGLFS)
   → giriş → konsolos-shell (EGLFS + Qt Wayland kompozitörü)
        ├─ kabuk içi uygulamalar (QML modülleri)
        ├─ konsolos-retro (libretro, ayrı süreç)
        └─ konsolos-app-runner (topluluk uygulamaları, ayrı süreçler)
```

Kabuk, Qt 6 ile yazılmış bir Wayland kompozitörüdür ve doğrudan KMS/DRM üzerinde çalışır; arada bir masaüstü ortamı yoktur. Ayrıntı (İngilizce): [architecture.md](docs/architecture.md).

## Kurulum

Raspberry Pi OS Trixie yüklü bir PocketTerm35'te:

```sh
git clone https://github.com/Zaryob/Konsolos.git
cd Konsolos
sudo scripts/install.sh --dry-run   # önce ne yapacağına bakın
sudo scripts/install.sh
```

Seçenekler, sistemde neyin değiştiği ve geri dönüş: [docs/tr/installation.md](docs/tr/installation.md).

## Cihaz hakkında

- Oyun tuşları ayrı bir gamepad değil, klavye tuşu olarak gelir. START Pause, SELECT SysRq'dur; A/B/X/Y/L/R aynı harflerle aynı kodları gönderir. Konsolos bu yüzden A/B/L/R'yi yalnızca bir metin kutusunda değilken kısayol sayar.
- Pil seviyesi yazılıma ulaşmıyor; arayüz bir yüzde göstermez.
- Panel 640×480'i yalnızca 75 Hz'te sunuyor.

Bütün ölçümler (İngilizce): [docs/device-notes.md](docs/device-notes.md).

## Katkı

Kod, yorumlar ve belgeler İngilizcedir. Konsolos İngilizce ve Türkçe konuşur; [yeni bir dil](i18n/README.md) iki dosyanın çevirisidir. Kurallar (İngilizce): [CONTRIBUTING.md](CONTRIBUTING.md).

Depoya oyun, BIOS ya da başka telifli dosya eklenmez. Ekran görüntülerindeki oyunlar, müzikler ve videolar bu proje için üretilmiş sınama dosyalarıdır.

## Lisans

[GPL-3.0](LICENSE).
