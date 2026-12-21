# Konsolos.Terminal

PocketTerm35'in terminal modülü: libvterm ve PTY üzerine kurulu terminali QML'e
`Konsolos.Terminal` adıyla sunar. Statik `konsolosterm` kütüphanesi ile bir QML
eklentisinden oluşur. konsolos-shell modülü AppHost üzerinden yükler; ayrı bir
Wayland uygulaması değildir. `libvterm-dev` (Debian) ya da `libvterm`
(Homebrew) gerekir.

## Dosyalar

| Dosya | Ne yapıyor |
| --- | --- |
| `src/ptyprocess.*` | `forkpty`, `TERM=xterm-256color`, `COLORTERM=truecolor`, çocuk süreçte sinyal sıfırlama |
| `src/vtscreen.*` | Qt'siz libvterm sarmalayıcı: 5000 satır kaydırma geçmişi, alternatif ekran, 256 renk ve truecolor, geniş karakterler, OSC başlık, OSC geri çağrısı |
| `src/keymap.*` | Qt tuşundan libvterm tuşuna eşleme |
| `src/terminalsession.*` | Tek sekme: `QSocketNotifier`, OSC 7 çalışma dizini, OSC 133 çıkış kodu ve süresi, önbelleklenmiş git dalı, mod adı, tek seferlik Ctrl/Alt, ayarlı değilse `PROMPT_COMMAND`/`PS0` ile bash kabuk entegrasyonu, sekme başına görünüm |
| `src/sshsessioninfo.*` | SSH sekmelerinin üst şeridi: adres, anahtar, gecikme, yönlendirme, tmux ve süre |
| `src/terminaltabs.*` | Sekme modeli |
| `src/terminalview.*` | `QQuickPaintedItem` çizici: kutu çizimi, imleç biçemleri, Shift+PgUp/PgDn ve sürükleyerek kaydırma, uzun basıp sürükleyerek panoya seçim, Ctrl+Shift+V yapıştırma |
| `src/boxdraw.*` | Kutu çizim karakterleri |
| `src/terminalthemes.*` | Temalar: Gece, Kehribar, Fosfor, Kâğıt |
| `src/terminalsettings.*` | Singleton; `~/.config/konsolos/konsolos.conf` içindeki `[terminal]` grubu: `fontFamily`, `fontSize` (11–17), `theme`, `cursorStyle` (`block`\|`bar`), `keybarMode` (`auto`\|`show`\|`hide`). `KONSOLOS_CONFIG` ortam değişkeni dosya yolunu geçersiz kılar |
| `src/sshconfig.*` | `ssh_config` ayrıştırıcısı; yalnızca kendi testi kullanıyor, `Konsolos.Ssh` ayrı bir ayrıştırıcıyla (`ssh/src/sshconfigfile.*`) çalışır |
| `qml/TerminalApp.qml` | Uygulama kökü |
| `qml/TerminalTabBar.qml` | Sekme çubuğu |
| `qml/TerminalStatusLine.qml` | Durum satırı |
| `qml/TerminalKeyBar.qml` | Tuş çubuğu |
| `qml/AppearancePanel.qml` | Görünüm paneli |
| `qml/` diğer parçalar | Küçük yardımcı bileşenler |
| `dev/` | `konsolos-term-dev` çalıştırıcısı; kurulmaz |
| `tests/` | Testler |

## Kabuk arayüzü

`TerminalApp` öğesinin dışarıya açtığı yüzey:

- `tabs`: sekme modeli.
- `initialCommand`: açılışta çalıştırılacak komut.
- `showSectionKeys`: L/R ipuçlarının gösterimi.
- `showOwnHints`: modülün kendi ipucu satırı.
- `reopenOnLastClose`: son sekme kapanınca yeni sekme açar.
- `menuOpen`: görünüm paneli açık mı.
- `hints`: ipucu listesi; her öğe `{ key, label, trailing }`.
- `allTabsClosed()`: sinyal; son sekme kapandı ve `reopenOnLastClose` kapalı.
- `newTab(command, sshHost)`: yeni sekme açar.
- `openMenu()`: START; görünüm panelini açar ya da kapatır.
- `prevSection()` / `nextSection()`: L/R; panel açıkken bölümler arasında, değilse sekmeler arasında gezer.
- `back()`: paneli ya da seçimi kapatır ve `true` döner; aksi hâlde `false`, çünkü terminalde B Esc'tir.
- `focusTerminal()`: odağı terminale verir.

Klavye:

- Ctrl+Shift+T: yeni sekme
- Ctrl+Shift+W: sekmeyi kapat
- ScrollLock: oyun tuşu kipi (A Enter, B geri, L/R sekme)
- Ctrl+PgUp / Ctrl+PgDn: sekme değiştir
- Shift+PgUp / Shift+PgDn: kaydır
- Ctrl+Shift+V: yapıştır

## Yerleşim

- Sekme çubuğu 32 px, durum satırı 22 px, tuş çubuğu 42 px.
- 640×456 ve 13 px yazıda (satır yüksekliği 16 px) tuş çubuğu açıkken 80×21 hücre.
- Tuş çubuğu kapalıyken 80×24 hücre. Notlarda 80×23 geçiyor; 390 px / 16 px = 24 satır ve btop varsayılan yerleşimiyle 24 satır istiyor.

## Kasıtlı olarak yapılmayanlar

Yazarken çalışan oyun tuşu kısayolları (Y basılı = Ctrl, R + yön tuşu = kaydırma)
yok: bu cihazda A/B/X/Y/L/R harf tuşlarıyla aynı tuş kodlarını gönderiyor. Bunun
yerine ScrollLock ile açılan ayrı bir kip var.

## Geliştirme

```
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build
```

Testler: `vtscreen_test`, `sshconfig_test`, `term_session_test`, `view_test`,
`settings_test`, `term_ui_test`.

Ortam değişkenleri:

- `KONSOLOS_TERM_NO_INTEGRATION=1`: bash kabuk entegrasyonunu kapatır.
- `KONSOLOS_TERM_FONT_DIR`: testlerde yazı tiplerini yükler.
- `KONSOLOS_SHOT_DIR`: `term_ui_test` ekran görüntülerinin dizini.

Çalıştırıcı: `build/term/konsolos-term-dev [--status] [command…]`

- `KONSOLOS_SHOT=file.png`: ekran görüntüsü yazar.
- `KONSOLOS_SHOT_DELAY`: görüntüden önceki bekleme.
- `KONSOLOS_SHOT_MENU=1`: görünüm paneli açıkken görüntü alır.
- F1 ya da Pause görünüm panelini açar; Alt+←/→ çalıştırıcıda L/R'dir.
