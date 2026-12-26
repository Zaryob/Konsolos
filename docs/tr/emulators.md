# Oyunlar ve emülatörler

*[English](../emulators.md)*

Konsolos eski oyun konsollarını taklit eden küçük programlarla (**çekirdek**) çalışır. İstediklerinizi ekrandan kurarsınız. Üç adımda oynar hâle gelirsiniz:

1. [Çekirdekleri kurun](#1-çekirdekleri-kurun)
2. [Oyunlarınızı kopyalayın](#2-oyunlarınızı-kopyalayın)
3. Ana ekranda **6**'ya basıp oyunu seçin

Konsolos oyun ya da BIOS dosyası indirmez. Bunları sahibi olduğunuz kartuş ve disklerden kendiniz sağlamalısınız.

## 1. Çekirdekleri kurun

Ana ekranda **6**'ya (Retro konsol), sonra emülatör listesi için **X**'e basın. Henüz hiçbiri kurulu değilse **A** da listeyi açar.

![Emülatör listesi](img/emulators.png)

- İlk satırdaki **Temel sistemlerin hepsini kur** çoğu kişi için yeterlidir: NES, SNES, Game Boy, Game Boy Color, Game Boy Advance, Mega Drive ve PlayStation. Toplam indirme 5 MB'tan azdır.
- Tek bir sistem kurmak için onu seçip **A**'ya basın. **X** indirmeyi durdurur.
- Kurulu bir emülatörde **A**, sorduktan sonra onu kaldırır. Oyunlarınız ve kayıtlarınız silinmez.

Yönetici parolası gerekmez; her şey yalnızca sizin kullanıcınıza kurulur. İnternet bağlantısı gerekir.

## 2. Oyunlarınızı kopyalayın

Her sistemin ev klasörünüzdeki `Games` içinde kendi klasörü vardır. Emülatörü kurunca klasörü de açılır. Eski bir sürümden kalma `Oyunlar` klasörünüz varsa Konsolos onu kullanmaya devam eder.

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

Bu üç sistem görüntüyü ekran kartına çizdirir. İnternetteki hazır dosyaları Raspberry Pi 5'in ekran kartıyla uyuşmadığı için cihazda kaynaktan derlenirler. Aynı listeden seçin; uzun sürdüğü için önce sorulur.

- Derleme bitene kadar cihazı prizde, Retro konsolu açık tutun.
- Temel sistemler bu üçünü kapsamaz.
- PSP'de yön tuşları hem analog çubuk hem yön tuşudur. Nintendo 64 ve Dreamcast'te çubuğun yerine geçer; oyun yön tuşlarını istiyorsa oyun içi menüde **Oyun ayarları → Tuşlar → Yön tuşları**'ndan değiştirin. Hangi tuşun ne olduğu da aynı ekranda yazar.
- Bu cihazda üçünde de birer oyun açıldı. Ağır sahnelerde, özellikle Dreamcast'te, kare atlanabilir.

### Kapak resmi eklemek

Oyunla aynı adda bir resmi `covers` klasörüne koyun:

```text
Games/nes/Oyunum.nes
Games/nes/covers/Oyunum.png
```

## BIOS dosyaları

Bazı konsollar kendi açılış yazılımını ister. Hangi dosyanın eksik olduğunu görmek için terminali açıp yazın:

```bash
konsolos-emulator bios
```

Dosyaları, adlarını değiştirmeden `~/.local/share/konsolos/retro/system/` klasörüne koyun. Listede "isteğe bağlı" yazanlar olmadan da oynanır.

## Oyunum görünmüyor

Sırayla bakın:

1. **Çekirdek kurulu mu?** **Emülatörler** listesine bakın (Retro konsolda **X**).
2. **Oyun doğru klasörde mi?** NES oyunu `Games/nes` içinde, alt klasörde değil.
3. **Uzantısı doğru mu?** `.nes`, `.sfc`, `.gba` gibi. `.rar` ve `.7z` dosyalarını önce açın.
4. Retro konsolu kapatıp yeniden açın; liste açılışta okunur.

Oyun açılmıyor ve "BIOS" diyorsa yukarıdaki BIOS bölümüne bakın.

## Terminalden kullanmak

Emülatörler ekranındaki her şey, biraz fazlasıyla, terminalden de yapılır. `konsolos-emulator` tek başına bir menü açar:

![Emülatör menüsü](img/emulator-menu.png)

Doğrudan komut da yazabilirsiniz:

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

Bir oyun yavaşsa ya da hatalı çalışıyorsa başka çekirdek deneyin: terminal menüsünde **Çekirdek değiştir**. SNES için `snes9x2010`, Game Boy Advance için `gpsp` daha hafiftir.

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
- **3DO:** Road Rash'in çekilmiş videoları mor ve turuncudur. Diskte de böyle kayıtlılar; menüler ve logo normal renktedir.
- **Akıcılık:** Ekran saniyede 75 kare gösterir, oyunların çoğu 60 kare üretir. *Akıcı* kip aradaki kareleri birbirine karıştırarak kaydırmayı düzgünleştirir; görüntü size bulanık gelirse *Keskin*'i seçin.
- **Dosyalar nereden geliyor?** libretro projesinin resmî sunucusundan (buildbot.libretro.com), şifreli bağlantıyla. Sunucu dosyalar için imza yayımlamaz; `konsolos-emulator` dosyanın bu cihaz için olduğunu ve yüklenebildiğini denetler, ama kaynağını ayrıca kanıtlayamaz. Bu sizin için önemliyse `--from-source` seçeneğini kullanın.
- **Lisans:** Listede "ticari değil" yazan çekirdekler ticari ürünlerde kullanılamaz. Evde oynamanız için bir engel değildir.
