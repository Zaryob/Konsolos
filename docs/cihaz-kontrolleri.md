# PocketTerm35 ölçümleri

## 20 Aralık 2026 ölçümleri

- Kart: Raspberry Pi 5 Model B Rev 1.1, 16 GB RAM. "1 GB" riski bu birim için geçerli değil.
- Giriş aygıtları (`/proc/bus/input/devices`): "My Company My Custom Pico Keyboard" (klavye), "My Company My Custom Pico Mouse", "1-005d Goodix Capacitive TouchScreen", "pwr_button". Joystick/gamepad aygıtı yok; oyun tuşları klavye tuşu olarak geliyor.
- Pil: `/sys/class/power_supply` boş, `Battery` aygıtı yok. I2C veriyolları var: `/dev/i2c-1`, `i2c-13`, `i2c-14`.
- Ekran: panel `/dev/dri/card0` üzerinde HDMI-A-1 konektöründe (DPI değil), monitör "YDK WS-35-640"; `config.txt` içinde `dtoverlay=waveshare-35dpi-5b` var. Sunulan kipler: 640x480@75 Hz (tercih edilen, güncel) ve 800x600@75 Hz — **60 Hz kip yok**. pt35-retro için sonuç: 60 Hz çekirdekler (NES/SNES 60.1) 75 Hz ekranda kare hızı eşlemesi ister (bir oyun karesi 1 ya da 2 yenilemede gösterilir); bu, mimari belgesindeki "Ekran 60 Hz değil" riskidir.
- Ses: yalnızca `vc4-hdmi-0` / `vc4-hdmi-1` (HDMI sesi) var. PipeWire masaüstü oturumunda çalışıyor. pt35-retro QAudioSink/PipeWire ile: 30 saniyelik oyun oturumunda underrun ve overrun yok.
- pt35-retro cihazda: FCEUmm kaynaktan derlendi, 9 ctest testinin hepsi geçiyor, bir oyun ~%10 CPU, 48 °C, kısılma yok.
- pt35-shell cihazda: Qt'nin varsayılan `wayland-egl` tampon entegrasyonu GL istemcilerini bozuk gösterdi (Pi 5 döşemeli tamponlar); `linux-dmabuf-unstable-v1` bunu düzeltiyor ve artık kabuğun varsayılanı.
- `kernel.sysrq` kurulumdan önce 438 idi (kurulum betiği 0 yapıyor).
- EGLFS çıkışı: kurulum betiği bağlı konektörü bulup /etc/pt35/eglfs-kms.json'u ona göre yazar (bu cihazda HDMI1).
