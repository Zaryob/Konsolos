# Cihaza kurulum

*[English](../installation.md)*

Konsolos, Raspberry Pi OS Trixie (Debian 13) üzerine kurulur. Kurulum betiği gereken paketleri kurar, kaynaktan derler ve dosyaları yerine koyar. Önce [cihaz ölçümlerine](../device-notes.md) (İngilizce) göz atın.

```sh
sudo apt install git                 # yoksa
git clone https://github.com/Zaryob/Konsolos.git
cd Konsolos
sudo scripts/install.sh --dry-run   # ne yapacağını gösterir, hiçbir şeyi değiştirmez
sudo scripts/install.sh             # paketler + derleme + dosyalar; ekran yöneticisine dokunmaz
sudo systemctl stop lightdm && sudo systemctl start greetd   # bir kez dene
sudo scripts/install.sh --enable --no-deps --only greeter    # açılışta hep Konsolos gelsin
```

| Seçenek | Ne yapar |
|---|---|
| `--dry-run` | Hiçbir şeyi değiştirmeden komutları yazar |
| `--no-deps` | Paket kurmaz; eksik olanları yalnızca listeler |
| `--tailscale` | Tailscale'in kendi deposunu ekler ve `tailscale` paketini kurar |
| `--only KATMAN` | Yalnızca bir katmanı kurar: `plymouth`, `greeter` ya da `shell` |
| `--enable` | greetd'yi açılışta etkinleştirir |

Ekran için Waveshare'in `waveshare-35dpi-5b.dtbo` dosyası `/boot/firmware/overlays/` içinde olmalı. Raspberry Pi OS ile gelmez; eksikse kurulum uyarır.

## Kurulumun sistemde değiştirdikleri

- `/usr/share/polkit-1/rules.d/60-konsolos.rules`: `sudo` grubundaki kullanıcı, cihazın başındaki oturumda servisleri parola sormadan başlatıp durdurabilir. İstemiyorsanız `/etc/polkit-1/rules.d/` içine aynı adda boş bir dosya koyun.
- `/usr/lib/sysctl.d/90-konsolos-sysrq.conf`: SELECT tuşu SysRq gönderdiği için çekirdeğin SysRq kısayollarını kapatır.
- `/usr/lib/systemd/system/getty@tty1.service.d/zz-konsolos.conf`: ilk metin konsolu parola sorar. Raspberry Pi OS orada kullanıcıyı parolasız açabiliyor, o oturum da kilit ekranının arkasında açık kalırdı.
- Kalıcı sistem günlüğü açılır; cihaz beklenmedik biçimde kapanırsa nedeni sonraki açılışta okunabilir.
- Çalışma zamanı araçları: PipeWire (ses), `tracepath`, `iperf3`, `sshfs`, `tmux`, `mpd`, Terminus yazı tipi ve (deposu açıksa) `7zip-rar`.

Betik `cmdline.txt`, `config.txt` ve `/etc/greetd/config.toml` dosyalarının yedeğini `/var/backups/konsolos/` altına alır. Geri dönmek için:

```sh
sudo scripts/uninstall.sh
```

Giriş ekranı açılmazsa SSH ya da `Ctrl+Alt+F2` ile başka bir konsola geçip `uninstall.sh` çalıştırılabilir.

## Klavye eki

PocketTerm35 klavyesindeki mikrodenetleyici, ekranın arka ışığını ve hoparlörün yükseltecini yönetir. Pi'den komut almaz. Programına yapılan küçük bir ek bunu değiştirir: parlaklık hızlı ayarlardan seçilir, Fn+C ile **Ekranı kapat** aynı işi yapar, Fn+W, Fn+E ve Fn+R Konsolos'un sesini değiştirir. Konsolos çalışmıyorken tuşlar eskisi gibidir.

```sh
konsolos-keyboard install
```

Komut önce klavyenin kendi programını `~/.local/share/konsolos/keyboard/` klasörüne kopyalar. Klavye yarım dakika kadar yanıt vermez. Ekle birlikte yükselteç tam açık durur, ses alıştığınızdan yüksek gelebilir; önce sesi kısın.

Klavyenin kendi programını geri koymak için:

```sh
konsolos-keyboard restore
```

`konsolos-keyboard status` ekin kurulu olup olmadığını söyler.

## Dil

Arayüzün ve komut satırı araçlarının dili sistem dilinden gelir. Türkçe için `sudo dpkg-reconfigure locales` ile `tr_TR.UTF-8` seçilip cihaz yeniden başlatılmalı. Türkçe dışındaki bütün dillerde Konsolos İngilizcedir.

Yalnızca Konsolos'un dilini değiştirmek için `~/.config/konsolos/env` dosyasına `export KONSOLOS_LANG=tr` yazıp oturumu yeniden açın. Bu, giriş ekranını değiştirmez.

## İsteğe bağlı parçalar

Kurulum oyun emülatörü getirmez. Ekrandan seçersiniz: **6** (Retro konsol) → **X** (Emülatörler); ayrıntısı [emulators.md](emulators.md).

```sh
konsolos-assistant install # Kâtip: yerel dil modeli, 1,1 GB
```

## Kullanıcı ayarları

| Dosya | İçerik |
|---|---|
| `~/.config/konsolos/konsolos.conf` | `[display]`, `[appearance]` **Ayarlar**'da seçtikleriniz; `[terminal]` yazı tipi, boyut, tema ([term/README.md](../../term/README.md)); `[retro]` akıcılık ve ölçek ([retro/README.md](../../retro/README.md)) |
| `~/.config/konsolos/apps.json` | Ana ekrandaki kutular. Varsa varsayılan listenin (`shell/data/apps.json`) tamamının yerine geçer; yoksa `/etc/konsolos/apps.json` |
| `~/.config/konsolos/retro/input.json` | Oyun tuşları |
| `~/.config/konsolos/retro/cores.json` | Sistem başına çekirdek tercihi |
| `~/.ssh/config.d/konsolos.conf` | SSH uygulamasının kayıtları |
