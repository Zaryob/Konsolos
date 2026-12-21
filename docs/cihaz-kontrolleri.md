# PocketTerm35 ölçümleri

## 20 Aralık 2026 ölçümleri

- Kart: Raspberry Pi 5 Model B Rev 1.1, 16 GB RAM. "1 GB" riski bu birim için geçerli değil.
- Giriş aygıtları (`/proc/bus/input/devices`): "My Company My Custom Pico Keyboard" (klavye), "My Company My Custom Pico Mouse", "1-005d Goodix Capacitive TouchScreen", "pwr_button". Joystick/gamepad aygıtı yok; oyun tuşları klavye tuşu olarak geliyor.
- Oyun tuşları (21 Aralık 2026, `evtest --grab /dev/input/event0`): START → `KEY_PAUSE` (119), SELECT → `KEY_SYSRQ` (99), A/B/X/Y → `KEY_A`/`KEY_B`/`KEY_X`/`KEY_Y`, L/R → `KEY_L`/`KEY_R`, D-pad → `KEY_UP`/`KEY_DOWN`/`KEY_LEFT`/`KEY_RIGHT`.
- Fn katmanı: `KEY_HOME`, `KEY_END`, `KEY_PAGEUP`, `KEY_PAGEDOWN`, `KEY_SCROLLLOCK`, `KEY_INSERT`, `KEY_ESC`, `KEY_PREVIOUSSONG`, `KEY_PLAYPAUSE`, `KEY_NEXTSONG` ve `KEY_LEFTMETA`+`KEY_L` birlikte; bir Fn birleşimi ekranı donanım düzeyinde kapatıyor (giriş olayı yok). Aygıt ayrıca `KEY_POWER` ve `KEY_SLEEP` bildiriyor.
- A/B/X/Y/L/R klavyedeki harf tuşlarıyla **aynı kodları** gönderir, yani oyun tuşları harf tuşlarından ayırt edilemez. Kısayollar bu yüzden START/SELECT ya da harf olmayan tuşlar kullanmalı.
- Pil (21 Aralık 2026): yazılıma ulaşan bir pil bilgisi yok. `/sys/class/power_supply` boş; I2C-1'de yalnızca dokunmatik (0x5d) yanıt veriyor; PMIC'in `BATT_V` ölçümü 0,0026 V; klavye denetleyicisinin seri kapısı pil verisi göndermiyor. Waveshare'in belgesi de yalnızca karttaki ışıklardan söz ediyor.
- Ekran: panel `/dev/dri/card0` üzerinde HDMI-A-1 konektöründe (DPI değil), monitör "YDK WS-35-640"; `config.txt` içinde `dtoverlay=waveshare-35dpi-5b` var. Sunulan kipler: 640x480@75 Hz (tercih edilen, güncel) ve 800x600@75 Hz — **60 Hz kip yok**. konsolos-retro için sonuç: 60 Hz çekirdekler (NES/SNES 60.1) 75 Hz ekranda kare hızı eşlemesi ister (bir oyun karesi 1 ya da 2 yenilemede gösterilir); bu, mimari belgesindeki "Ekran 60 Hz değil" riskidir.
- Ses: yalnızca `vc4-hdmi-0` / `vc4-hdmi-1` (HDMI sesi) var. PipeWire masaüstü oturumunda çalışıyor. konsolos-retro QAudioSink/PipeWire ile: 30 saniyelik oyun oturumunda underrun ve overrun yok.
- konsolos-retro cihazda: FCEUmm kaynaktan derlendi, 9 ctest testinin hepsi geçiyor, bir oyun ~%10 CPU, 48 °C, kısılma yok.
- konsolos-shell cihazda: Qt'nin varsayılan `wayland-egl` tampon entegrasyonu GL istemcilerini bozuk gösterdi (Pi 5 döşemeli tamponlar); `linux-dmabuf-unstable-v1` bunu düzeltiyor ve artık kabuğun varsayılanı.
- `kernel.sysrq` kurulumdan önce 438 idi (kurulum betiği 0 yapıyor).
- EGLFS çıkışı: kurulum betiği bağlı konektörü bulup /etc/konsolos/eglfs-kms.json'u ona göre yazar (bu cihazda HDMI1).
