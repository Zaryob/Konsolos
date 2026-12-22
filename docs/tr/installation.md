# Cihaza kurulum

*[English](../installation.md)*

Konsolos, Raspberry Pi OS Trixie (Debian 13) üzerine kurulur. Kurulum betiği gereken paketleri kurar, kaynaktan derler ve dosyaları yerine koyar. Önce [cihaz ölçümlerine](../device-notes.md) (İngilizce) göz atın.

```sh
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
| `--remove-old` | Eski `pt35` adlı dosyaları siler |

## Kurulumun sistemde değiştirdikleri

- `/etc/polkit-1/rules.d/60-konsolos.rules`: `sudo` grubundaki kullanıcı, cihazın başındaki oturumda servisleri parola sormadan başlatıp durdurabilir. İstemiyorsanız bu dosyayı silin.
- `/etc/sysctl.d/90-konsolos-sysrq.conf`: SELECT tuşu SysRq gönderdiği için çekirdeğin SysRq kısayollarını kapatır.
- Kalıcı sistem günlüğü açılır; cihaz beklenmedik biçimde kapanırsa nedeni sonraki açılışta okunabilir.
- Çalışma zamanı araçları: `tracepath`, `iperf3`, `sshfs`, `tmux`, `mpd`, Terminus yazı tipi ve (deposu açıksa) `7zip-rar`.

Betik `cmdline.txt`, `config.txt` ve `/etc/greetd/config.toml` dosyalarının yedeğini `/var/backups/konsolos/` altına alır. Geri dönmek için:

```sh
sudo scripts/uninstall.sh
```

Giriş ekranı açılmazsa SSH ya da `Ctrl+Alt+F2` ile başka bir konsola geçip `uninstall.sh` çalıştırılabilir.

## Dil

Arayüzün ve komut satırı araçlarının dili sistem dilinden gelir. Türkçe için `sudo dpkg-reconfigure locales` ile `tr_TR.UTF-8` seçilip cihaz yeniden başlatılmalı. Türkçe dışındaki bütün dillerde Konsolos İngilizcedir.

Yalnızca Konsolos'un dilini değiştirmek için `~/.config/konsolos/env` dosyasına `export KONSOLOS_LANG=tr` yazıp oturumu yeniden açın. Bu, giriş ekranını değiştirmez.

## İsteğe bağlı parçalar

```sh
konsolos-emulator          # oyun çekirdekleri (ayrıntı: emulatorler.md)
konsolos-assistant install # Kâtip: yerel dil modeli, 1,1 GB
```

## Eski adla (pt35) kurulmuş cihaz

Komutlar, dizinler ve servis dosyaları eskiden `pt35-…` adını taşıyordu. Böyle bir cihazda ilk kurulum tam olmalı; ayarlar yeni adlara kopyalanır, eski dosyalar açık oturum bozulmasın diye yerinde kalır:

```sh
sudo scripts/install.sh --no-deps        # yeni adları eskilerin yanına kurar
sudo reboot
sudo scripts/install.sh --remove-old     # giriş yaptıktan sonra eski dosyaları siler
```

Kendi betiklerinizde `PT35_…` ortam değişkenleri varsa adlarını `KONSOLOS_…` yapın.

## Kullanıcı ayarları

| Dosya | İçerik |
|---|---|
| `~/.config/konsolos/konsolos.conf` | `[display] off_after_minutes` boşta ekran kapanması (dakika, 0 = asla); `[terminal]` yazı tipi, boyut, tema ([term/README.md](../../term/README.md)); `[retro]` akıcılık ve ölçek ([retro/README.md](../../retro/README.md)) |
| `~/.config/konsolos/apps.json` | Ana ekrandaki kutular. Varsa varsayılan listenin (`shell/data/apps.json`) tamamının yerine geçer; yoksa `/etc/konsolos/apps.json` |
| `~/.config/konsolos/retro/input.json` | Oyun tuşları |
| `~/.config/konsolos/retro/cores.json` | Sistem başına çekirdek tercihi |
| `~/.ssh/config.d/konsolos.conf` | SSH uygulamasının kayıtları |
