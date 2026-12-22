# Oyunlar ve emülatörler

*[English](../emulators.md)*

Konsolos eski oyun konsollarını taklit eden küçük programlarla (**çekirdek**) çalışır. Çekirdekleri `konsolos-emulator` kurar. Üç adımda oynar hâle gelirsiniz:

1. [Çekirdekleri kurun](#1-çekirdekleri-kurun)
2. [Oyunlarınızı kopyalayın](#2-oyunlarınızı-kopyalayın)
3. Ana ekranda **6**'ya basın

`konsolos-emulator` oyun ya da BIOS dosyası indirmez. Bunları sahibi olduğunuz kartuş ve disklerden kendiniz sağlamalısınız.

## 1. Çekirdekleri kurun

Terminali açın ve yazın:

```bash
konsolos-emulator
```

![Emülatör menüsü](img/emulator-menu.png)

- **Temel sistemleri kur** çoğu kişi için yeterlidir: NES, SNES, Game Boy, Game Boy Color, Game Boy Advance, Mega Drive ve PlayStation. Toplam indirme 5 MB'tan azdır.
- **Sistem seç ve kur** listeden seçmenizi sağlar. **Boşluk** işaretler, **Enter** onaylar.

![Sistem seçimi](img/emulator-select.png)

Yönetici parolası gerekmez; her şey yalnızca sizin kullanıcınıza kurulur. İnternet bağlantısı gerekir.

## 2. Oyunlarınızı kopyalayın

Her sistemin ev klasörünüzdeki `Games` içinde kendi klasörü vardır. Klasörleri oluşturmak için menüden **Oyun klasörleri ve oyun kopyalama**'yı seçin; ekranda cihazınızın adresiyle hazır bir komut da görürsünüz. Eski bir sürümden kalma `Oyunlar` klasörünüz varsa Konsolos onu kullanmaya devam eder.

**Başka bir bilgisayardan** (macOS, Linux ya da Windows terminali):

```bash
scp "Oyunum.nes" KULLANICI@CİHAZ-ADRESİ:Games/nes/
```

**USB bellekle:** belleği takın, Dosyalar'da oyunu kopyalayıp `Games/nes` gibi doğru klasöre yapıştırın.

| Klasör | Sistem | Boyut | BIOS |
|---|---|---|---|
| `nes` | NES | 0,7 MB | |
| `snes` | SNES | 1 MB | |
| `gb`, `gbc` | Game Boy, Game Boy Color | 0,5 MB (ortak) | |
| `gba` | Game Boy Advance | 0,5 MB | |
| `md`, `sms`, `gg` | Mega Drive, Master System, Game Gear | 1,2 MB (ortak) | |
| `psx` | PlayStation | 0,6 MB | isteğe bağlı |
| `pce` | PC Engine | 0,6 MB | |
| `ngp` | Neo Geo Pocket | 0,1 MB | |
| `wswan` | WonderSwan | 0,1 MB | |
| `vb` | Virtual Boy | 0,1 MB | |
| `lynx` | Atari Lynx | 0,1 MB | gerekebilir |
| `a2600`, `a7800` | Atari 2600, Atari 7800 | 0,5 MB, 0,1 MB | |
| `arcade` | Arcade | 22 MB | oyuna göre |
| `pokemini` | Pokémon Mini | 0,1 MB | |
| `3do` | 3DO | 1,4 MB | isteğe bağlı |
| `n64`, `dreamcast`, `psp` | Nintendo 64, Dreamcast, PSP | cihazda derlenir ([ayrıntı](#nintendo-64-dreamcast-ve-psp)) | Dreamcast için isteğe bağlı |

**PlayStation için ipucu:** bir oyun `.cue` ve `.bin` dosyalarından oluşuyorsa ikisini de kopyalayın; listede yalnızca `.cue` görünür. Tek dosyalık `.chd` biçimi daha rahattır.

**Birden çok diskli oyunlar:** diskleri aynı klasöre koyun ve adları satır satır yazan bir `.m3u` dosyası ekleyin. Listede tek oyun görünür; disk değiştirmek için oyun içi menüde **Disk** satırını kullanın.

```text
Oyunum (Disk 1).chd
Oyunum (Disk 2).chd
```

**Arcade için ipucu:** `.zip` dosyalarını açmadan kopyalayın. Oyun dosyası çekirdeğin beklediği sürümle uyuşmazsa açılmaz; bu durumda diğer çekirdeği (`mame2003_plus`) deneyin.

### Nintendo 64, Dreamcast ve PSP

Bu üç sistem görüntüyü ekran kartına çizdirir. İnternetteki hazır dosyaları Raspberry Pi 5'in ekran kartıyla uyuşmadığı için `konsolos-emulator` onları cihazda kaynaktan derler:

```bash
konsolos-emulator install n64
```

- Derleme uzun sürer; cihazı prize takın. Eksik bir geliştirme paketi varsa araç adını söyler.
- "Temel" ve "hepsi" seçimleri bu üçünü kapsamaz; adlarıyla ayrıca kurulur (`n64`, `dreamcast`, `psp`).
- Yön tuşları bu sistemlerde analog çubuğun yerine geçer. Oyun yön tuşlarını istiyorsa oyun içi menüde **Oyun ayarları → Yön tuşları**'nı *Yön* yapın. **1** ve **2** tuşları L2 ve R2, **T F G H** sağ çubuktur.
- Bu cihazda üçünde de birer oyun açıldı. Ağır sahnelerde, özellikle Dreamcast'te, kare atlanabilir.

### Kapak resmi eklemek

Oyunla aynı adda bir resmi `covers` klasörüne koyun:

```text
Games/nes/Oyunum.nes
Games/nes/covers/Oyunum.png
```

## BIOS dosyaları

Bazı konsollar kendi açılış yazılımını ister. Hangi dosyanın eksik olduğunu görmek için:

```bash
konsolos-emulator bios
```

Dosyaları, adlarını değiştirmeden `~/.local/share/konsolos/retro/system/` klasörüne koyun. Listede "isteğe bağlı" yazanlar olmadan da oynanır.

## Oyunum görünmüyor

Sırayla bakın:

1. **Çekirdek kurulu mu?** `konsolos-emulator status`
2. **Oyun doğru klasörde mi?** NES oyunu `Games/nes` içinde, alt klasörde değil.
3. **Uzantısı doğru mu?** `.nes`, `.sfc`, `.gba` gibi. `.rar` ve `.7z` dosyalarını önce açın.
4. Retro konsolu kapatıp yeniden açın; liste açılışta okunur.

Oyun açılmıyor ve "BIOS" diyorsa yukarıdaki BIOS bölümüne bakın.

## Komutlarla kullanmak

Menü yerine doğrudan komut yazabilirsiniz:

```bash
konsolos-emulator list               # neler var, neler kurulu
konsolos-emulator install nes gba    # sistem adıyla kur
konsolos-emulator install nestopia   # belirli bir çekirdeği kur
konsolos-emulator update             # kurulu olanları yenile
konsolos-emulator remove gba         # kaldır (oyunlarınıza dokunmaz)
konsolos-emulator status             # özet: çekirdekler, eksik BIOS, oyun sayısı
```

Türkçe adlar da çalışır: `liste`, `kur`, `guncelle`, `kaldir`, `durum`.

`--dry-run` hiçbir şeyi değiştirmeden ne yapılacağını yazar. `--yes` soru sormaz. `--from-source` hazır dosyayı indirmek yerine cihazda derler; uzun sürer ve çoğu kişiye gerekmez.

### Aynı sistem için iki çekirdek

Bir oyun yavaşsa ya da hatalı çalışıyorsa başka çekirdek deneyin: menüde **Çekirdek değiştir**. SNES için `snes9x2010`, Game Boy Advance için `gpsp` daha hafiftir.

## Kayıtlarım nerede?

Hepsi `~/.local/share/konsolos/retro/` altındadır. Yedek almak için bu klasörü kopyalamak yeter.

| Klasör | İçinde ne var |
|---|---|
| `saves` | Oyunun kendi kayıtları (kartuş pili) |
| `states` | Menüden aldığınız anlık kayıtlar |
| `screenshots` | Ekran görüntüleri |
| `system` | BIOS dosyaları |
| `cores` | Çekirdekler |

Çekirdek kaldırmak ya da Konsolos'u kaldırmak kayıtlarınızı ve oyunlarınızı silmez.

## Bilmeniz gerekenler

- **Hangi konsollar neden yok?** Saturn ve Nintendo DS burada sunulmaz: Saturn çekirdekleri bu cihaz için ağır, Nintendo DS iki ekran ister.
- **3DO:** oyunlar açılıyor, ama renkler yanlış (morumsu) çıkıyor.
- **Akıcılık:** Ekran saniyede 75 kare gösterir, oyunların çoğu 60 kare üretir. *Akıcı* kip aradaki kareleri birbirine karıştırarak kaydırmayı düzgünleştirir; görüntü size bulanık gelirse *Keskin*'i seçin.
- **Dosyalar nereden geliyor?** libretro projesinin resmî sunucusundan (buildbot.libretro.com), şifreli bağlantıyla. Sunucu dosyalar için imza yayımlamaz; `konsolos-emulator` dosyanın bu cihaz için olduğunu ve yüklenebildiğini denetler, ama kaynağını ayrıca kanıtlayamaz. Bu sizin için önemliyse `--from-source` seçeneğini kullanın.
- **Lisans:** Listede "ticari değil" yazan çekirdekler ticari ürünlerde kullanılamaz. Evde oynamanız için bir engel değildir.
