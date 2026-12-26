# Konsolos kullanım kılavuzu

*[English](../user-guide.md)*

Konsolos, PocketTerm35'i açtığınızda karşınıza çıkan her şeydir: giriş ekranı, ana ekran, terminal, dosyalar, ağ ayarları ve oyunlar. Bu kılavuz cihazı eline ilk kez alan biri için yazıldı; Linux bilmeniz gerekmez.

- [İlk beş dakika](#ilk-beş-dakika)
- [Tuşlar](#tuşlar)
- [Wi-Fi'ye bağlanmak](#wi-fiye-bağlanmak)
- [Bluetooth cihazı eşleştirmek](#bluetooth-cihazı-eşleştirmek)
- [Dosyalarla çalışmak](#dosyalarla-çalışmak)
- [Terminal](#terminal)
- [Başka bir bilgisayara bağlanmak (SSH)](#başka-bir-bilgisayara-bağlanmak-ssh)
- [Kâtip: terminalde yardım](#kâtip-terminalde-yardım)
- [Cihazın durumu ve kapatma](#cihazın-durumu-ve-kapatma)
- [Bildirimler](#bildirimler)
- [Müzik ve video](#müzik-ve-video)
- [Pinler](#pinler)
- [Topluluk uygulamaları](#topluluk-uygulamaları)
- [Oyun oynamak](#oyun-oynamak)
- [Bir şey ters giderse](#bir-şey-ters-giderse)
- [Sınırlar](#sınırlar)

Konsolos'u cihaza kurmak için [kurulum.md](installation.md), oyun emülatörleri için [emulators.md](emulators.md).

## İlk beş dakika

1. Cihazı açın. Açılış ekranından sonra giriş ekranı gelir.

   ![Giriş ekranı](img/login.png)

2. Parolanızı yazıp **Enter**'a basın. Ne yazdığınızı görmek için **F2**, klavye düzenini değiştirmek için **F3**.
3. Ana ekran açılır. Ok tuşlarıyla bir kutu seçin, **A** ya da **Enter** ile açın. Kutunun köşesindeki sayıya (**1**–**6**) basmak da onu açar.
4. Geri dönmek için **SELECT**'i basılı tutun. Nerede olursanız olun ana ekrana dönersiniz.

![Ana ekran](img/home.png)

**Ana ekranda ne duracağını seçmek.** Altı uygulamalık yer vardır. **Uygulamalar** (**X**) hepsini listeler. Bir kutunun üstünde **Y**'ye basınca yerine başka uygulama koyabilir ya da kutuyu taşıyabilirsiniz. Tersi de olur: **Uygulamalar**'da bir uygulamanın üstünde **Y**'ye basıp yerini seçin.

Ekranın en altındaki çubuk, bulunduğunuz yerde hangi tuşun ne yaptığını hep gösterir. Takıldığınızda önce oraya bakın.

## Tuşlar

Üç tuşu bilmek yeter:

| Tuş | Ne yapar |
|---|---|
| **SELECT** | Bir kez: son açtığınız beş uygulamanın paneli. İki kez: bir önceki uygulama. Basılı tutma: ana ekran. |
| **START** | Bulunduğunuz uygulamanın menüsü. Ana ekranda [hızlı ayarlar](#hızlı-ayarlar). |
| **Ok tuşları** | Seçimi gezdirir. |

![Geçiş paneli](img/switcher.png)

Panelde ◀ ▶ uygulama seçer, **A** açar. **1**–**5** tuşları o sayıyı taşıyan uygulamayı açar. **L** ve **R** sesi değiştirir.

Panel ve menü, tuşu bıraktığınızda açılır. **SELECT** ya da **START** basılıyken başka bir tuş kendi işini yapar:

| Tuşlar | Ne yapar |
|---|---|
| **SELECT** basılıyken **START** | Ana ekran |
| **SELECT** basılıyken **B** | Esc |
| **START** basılıyken **Y** | [Ayarlar](#ayarlar) |

Diğer oyun tuşları:

| Tuş | Ne yapar |
|---|---|
| **A** | Aç, onayla (Enter ile aynı) |
| **B** | Geri. Uygulamanın ilk sayfasındaysanız ana ekrana döner. |
| **X**, **Y** | Uygulamaya göre değişir; alt çubukta yazar |
| **L**, **R** | Önceki ve sonraki bölüm |

> **A'ya bastım, ekrana "a" yazdı.** Cihazın A, B, X, Y, L ve R düğmeleri klavyedeki aynı harflerle birebir aynı sinyali gönderir. Bu yüzden bir yazı kutusundayken ya da terminaldeyken harf olarak yazılırlar. Yazı kutusunda onaylamak için **Enter**, vazgeçmek için **Esc** kullanın. Esc'i oyun tuşlarıyla da verebilirsiniz: **SELECT** basılıyken **B**'ye basın.

Klavye kullanmayı sevenler için kısayollar:

| Kısayol | Ne yapar |
|---|---|
| Ctrl+Shift+Boşluk | Geçiş paneli |
| Ctrl+Shift+0 … 6 | Doğrudan ana ekran, Terminal, SSH, Dosyalar, Sistem, Ağ, Retro konsol |
| Ctrl+Shift+K | Terminalde ve Sistem, Ağ, SSH ekranlarında Kâtip |
| Alt+Tab | Bir önceki uygulama |
| Ctrl+Alt+Q | Öndeki dış pencereyi kapat |
| Kilit tuşu (Fn katmanında) | Ekranı kilitle |

Klavyenin Fn katmanında şu tuşlar da vardır. Her uygulamada ve kilit ekranında çalışırlar:

| Kısayol | Ne yapar |
|---|---|
| Fn+T, Fn+Y, Fn+U | Önceki parça, duraklat ya da çal, sonraki parça |
| Fn+W, Fn+E, Fn+R | Sustur, sesi kıs, sesi aç |
| Fn+-, Fn+= | Parlaklığı azalt, artır |
| Fn+C | Ekranı kapat ya da aç |

Ekranın altında yeni ses ya da parlaklık düzeyi kısa süre görünür. Fn+W, Fn+E ve Fn+R Konsolos'un sesini yalnız [klavye ekiyle](installation.md#klavye-eki) değiştirir; ek yokken yalnız dahili hoparlöre etki ederler ve düzey görünmez.

## Wi-Fi'ye bağlanmak

![Ağ ekranı](img/network.png)

1. Ana ekranda **5** (Ağ).
2. Ağınızı seçip **A**'ya basın.
3. İstenirse parolayı yazın, **Enter**'a basın.

Bağlantı kurulana kadar listede ağın altında **bağlanıyor…**, kurulunca yanında **bağlı** yazar.

Sağ tarafta IP adresiniz ve bağlantı bilgileri görünür. Listeyi yenilemek için **Y**. Kayıtlı bir ağı silmek için üstündeyken **X**'e basıp **Unut**'u seçin. O ağa bağlıysanız bağlantı kesilir.

Adını yayımlamayan ağlar listede çıkmaz. Onları **START → Gizli ağ ekle** ile ekleyin.

**Adresi elle vermek** için bağlı olduğunuz ağda **A**'ya basın ya da **START → Bağlantı ayarları**'nı seçin. İlk satırda ▶ **Otomatik**'ten **Elle**'ye geçirir. Adresi, ağ geçidini ve DNS sunucularını yazın, **Uygula**'ya gelip **A**'ya basın. **B** hiçbir şeyi değiştirmeden çıkar.

**Araçlar** bölümünde (R ile geçin) ping, DNS sorgusu ve açık portlar vardır. "İnternet mi yavaş, site mi?" sorusunun en kısa cevabı orada 1.1.1.1'e ping atmaktır.

## Bluetooth cihazı eşleştirmek

![Bluetooth ekranı](img/bluetooth.png)

1. Kulaklığınızı ya da klavyenizi eşleştirme kipine alın.
2. **Ağ** uygulamasında **R** ile **Bluetooth** bölümüne geçin.
3. **Y** ile taramayı başlatın, cihazınız görününce seçip **A**'ya basın.
4. Ekranda bir kod çıkarsa cihazdaki kodla aynı olduğunu görüp **Eşleştir**'i seçin. Klavyelerde kodu klavyenin kendisinde yazıp Enter'a basmanız istenir.

Eşleşen cihaza bağlanmak ya da bağlantıyı kesmek için yine **A**, unutmak için **X**'e iki kez. Eşleşen cihaz bir dahaki sefere açtığınızda kendisi bağlanır.

### Kulaklık

Kulaklık bağlanınca ses ona geçer. Bluetooth ekranının sağında codec'i, gecikmesi ve bildiriyorsa pili yazar. **▶** oradaki **Ses çıkışı** listesine geçer; kulaklık ile hoparlör arasında buradan seçim yaparsınız.

Müzik çalarken kulaklığın bağlantısı koparsa müzik durur, yani hoparlörden çalmaya başlamaz. Çıkan uyarıda **A** hoparlörde sürdürür.

Bluetooth'ta ses geç gelir ve bu, oyunlarda fark edilir. Kulaklık bağlıyken oyun açtığınızda gecikmeyi gösteren bir pencere çıkar: **A** kulaklıkla oynatır, **X** oyundan çıkana kadar hoparlöre geçer.

Bluetooth hiç çalışmıyorsa ekranda nedeni yazar ve **A** düzeltmeyi dener: yazılımla engellenmişse **Engeli kaldır**, hizmeti çalışmıyorsa **Hizmeti başlat**.

## Dosyalarla çalışmak

![Dosyalar](img/files.png)

Solda yerler ve takılı sürücüler, ortada dosyalar, sağda seçili dosyanın önizlemesi durur.

| Yapmak istediğiniz | Tuş |
|---|---|
| Klasöre girmek / bir üste çıkmak | **A** ya da **▶** / **◀** |
| Sol sütuna geçip geri dönmek | **L** ve **R** |
| Birkaç dosyayı işaretlemek | Her birinde **X** |
| Kopyala, taşı, ad değiştir, sıkıştır, sil | **START** |
| Bu klasörde terminal açmak | **Y** |
| Gizli dosyaları göstermek ya da saklamak | **.** (nokta) ya da **START → Gizlileri göster** |

Bir dosyayı başka yere kopyalamak: dosyada **START → Kopyala**, hedef klasöre gidin, **START → Yapıştır**. Aynı adda bir dosya varsa üstüne yazılmaz, yenisinin adına "(2)" eklenir. Taşımak için seçtiğiniz dosya yapıştırana kadar soluk görünür. "Çöpe at" dosyayı kalıcı silmez, çöp kutusuna taşır.

Bir resimde **A** onu tam ekran açar; ◀ ▶ klasördeki önceki ve sonraki resme geçer, **B** kapatır. Oyunlarda aldığınız ekran görüntüleri solda **Oyun resimleri** altındadır.

USB bellek takınca solda **yeni** işaretiyle görünür; seçince bağlanıp açılır. Çıkarmadan önce yanındaki ⏏ simgesine dokunun.

### Başka bir bilgisayarın dosyaları

SSH uygulamasına eklediğiniz bilgisayarlar sol sütunda **Ağ** başlığı altında da durur. **L** ile sütuna geçin, bilgisayarı seçip **A**'ya basın; dosyaları kendi klasörünüz gibi açılır. İşiniz bitince üzerindeyken **X** bağlantıyı ayırır.

- Bilgisayara önce bir kez SSH ile bağlanıp parmak izini onaylamış olmanız ve parola yerine **anahtar** kullanmanız gerekir; Dosyalar parola sormaz.
- Ağ klasöründe çöp kutusu yoktur. Sildiğiniz dosya geri gelmez, bu yüzden Konsolos ayrıca sorar.

Dosya adının yanındaki **M** ve **?** harfleri yalnızca Git kullananları ilgilendirir: değişmiş ve henüz eklenmemiş dosya.

## Terminal

![Terminal](img/terminal.png)

| Yapmak istediğiniz | Tuş |
|---|---|
| Yeni sekme | Ctrl+Shift+T |
| Sekmeyi kapatmak | Ctrl+Shift+W |
| Sekmeler arasında geçmek | Ctrl+PgUp / Ctrl+PgDn |
| Yukarı kaydırmak | Shift+PgUp |
| Yapıştırmak | Ctrl+Shift+V |
| Yazı boyutu ve renk teması | **START** |
| Harf yerine oyun tuşlarını kullanmak | ScrollLock |

Metin kopyalamak için ekrana parmağınızı basılı tutup sürükleyin.

ScrollLock'a basınca A tuşu Enter olur, L ve R sekme değiştirir. Köşede "Oyun tuşu kipi" yazar; yeniden basınca harflere dönersiniz.

Bir komut hatayla biterse sekme hemen kapanmaz, hatayı okuyabilirsiniz. **Enter** kapatır, **R** yeniden dener.

## Kâtip: terminalde yardım

![Kâtip](img/katip.png)

Kâtip, terminalde takıldığınızda komut öneren küçük bir dil modelidir. Cihazın üzerinde çalışır; sorularınız internete gitmez.

Terminaldeyken **Ctrl+Shift+K** paneli açar.

- Hiçbir şey yazmadan **Enter**: son komutun hatasını açıklar ve düzeltilmiş komutu önerir.
- Bir soru yazıp **Enter**: "bu klasörde 100 MB üstü dosyaları bul" gibi.
- **A** öneriyi komut satırına yazar, **Y** kopyalar, **B** paneli kapatır. **Tab** başka bir öneri, **↑↓** önceki sorular.

Kâtip komutu kendisi çalıştırmaz; satıra yazar, Enter'a siz basarsınız. Küçük bir modeldir ve yanılabilir; çalıştırmadan önce komutu okuyun. Dosya silen ya da sistemi değiştiren önerilerin altında ayrıca uyarı çıkar.

Bir kez kurmanız gerekir. Kurulum modeli (1,1 GB) indirir ve çalıştırıcıyı cihazda derler; yarım saat kadar sürer, cihazı prize takın:

```bash
konsolos-assistant install
```

Yanıt bu cihazda 10–20 saniye sürer. Model 5 dakika kullanılmayınca belleği boşaltmak için kapanır, bir sonraki soruda yeniden açılır. Oyun ya da video açıkken, pil azken ve işlemci çok ısınmışken Kâtip çalışmaz; panelin başlığında nedeni yazar.

### Sistem, Ağ ve SSH ekranlarında Kâtip

![SSH ekranında Kâtip](img/katip-ssh.png)

**START → Kâtip'e sor** ya da **Ctrl+Shift+K** aynı paneli bu ekranlarda da açar. Kâtip önce cihaza bakar ve ne bulduğunu söyler; bu birkaç saniye sürer:

- Sistem ekranında işlemciye, belleğe, diske, sıcaklığa, güce ve hata veren servislere bakar. **Servisler** bölümünde seçili servise ve günlüğüne bakar.
- Ağ ekranında Wi-Fi bağlantısına, yönlendiriciye, internete ve DNS'e bakar.
- SSH ekranında seçili sunucuya bağlanmayı dener, olmuyorsa nedenini söyler.

Bulgunun altında işe yarayacak bir komut durur. **A** yeni bir terminal sekmesi açıp komutu oraya yazar, Enter'a siz basarsınız. **Tab** sıradaki komutu gösterir, **B** paneli kapatır.

Soru sormak için **X**'e basın, soruyu yazın ve **Enter**'a basın.

## Başka bir bilgisayara bağlanmak (SSH)

![SSH](img/ssh.png)

Yeşil nokta bilgisayarın açık olduğunu, gri nokta ulaşılamadığını gösterir.

**Yeni bir bilgisayar eklemek:** **START → Yeni sunucu**. Ad, kullanıcı ve adresi yazın; alanlar arasında **Tab** ile gezin, **START** ile kaydedin.

**Bağlanmak:** seçip **A**. Terminalde açılır. Üstteki şeritte adres, gecikme ve bağlantının ne kadardır açık olduğu yazar.

**Bağlantı koparsa** (Wi-Fi gitti, cihaz uyudu) sekme kapanmaz; Konsolos aynı sekmede kendiliğinden yeniden bağlanmayı dener, eski yazılar yerinde kalır. Karşı tarafta çalışan işin de sürmesini istiyorsanız orada `tmux` kullanın.

İlk bağlantıda bir **parmak izi** gösterilir. Bu, karşıdaki bilgisayarın kimliğidir. Kendi ağınızdaki bir cihazsa genellikle güvenle onaylayabilirsiniz; emin değilseniz bilgisayarın sahibine sorun.

![Parmak izi sorusu](img/ssh-fingerprint.png)

Daha önce bağlandığınız bir bilgisayar için **"Sunucunun kimliği değişmiş"** uyarısı görürseniz durun. Bilgisayar yeniden kurulmuş olabilir, ama biri araya girmeye çalışıyor da olabilir. Konsolos bu durumda bağlanmaz; ne yapacağınız ekranda yazar.

> `~/.ssh/config` dosyasını elle düzenliyorsanız: Konsolos kendi kayıtlarını ayrı bir dosyada (`~/.ssh/config.d/konsolos.conf`) tutar. Sizin dosyanızın başına yalnızca bir kez `Include config.d/*` satırı ekler, başka hiçbir yerine dokunmaz.

## Cihazın durumu ve kapatma

![Sistem](img/system.png)

**Sistem** uygulamasının dört bölümü vardır; **L** ve **R** ile gezilir.

- **Genel:** işlemci, sıcaklık, bellek, disk. Sıcaklığın yanında "kısma yok" yazıyorsa her şey yolunda.
- **İşlemler:** cihazı ne yavaşlatıyor? En çok yoran en üsttedir. Takılan bir programı seçip **A → Durdur** deyin.
- **Servisler:** arka planda çalışanlar.
- **Güç:** güncelle, ekranı kapat, kilitle, yeniden başlat, kapat.

Kapatmanın en kısa yolu: ana ekranda **START → Kapat**.

### Hızlı ayarlar

![Hızlı ayarlar](img/quick-settings.png)

Ana ekranda **START** hızlı ayarları açar. Ok tuşlarıyla gezin, **A**'ya basın.

- **Wi-Fi** ve **Bluetooth** açılıp kapanır, neye bağlı olduğunuzu da gösterir.
- **Kâtip** ve **Konsol** o ekranları açar.
- Bir şey çalıyorsa adı ve duraklatma düğmesi buradadır.
- **Ses** satırında ◀ ▶ sesi değiştirir.
- **Parlaklık** satırında ◀ ▶ parlaklığı değiştirir. Bu satır yalnız [klavye ekiyle](installation.md#klavye-eki) görünür. Parlaklık, oturumu yeniden açınca aynı kalır.
- En alttaki sıra cihazı kilitler, ekranı kapatır, oturumu kapatır, yeniden başlatır ve cihazı kapatır.
- **Y** ya da üstteki düğme [Ayarlar](#ayarlar)'ı açar.

Ses ayarı geçiş panelinde (**SELECT**, sonra **L** ve **R**) ve oyunun duraklatma menüsünde de vardır.

**Kilitlemek** için hızlı ayarlardan **Kilitle**'yi seçin ya da Fn katmanındaki kilit tuşuna basın. Kilidi parolanızla açarsınız; kilitliyken hiçbir tuş arkadaki uygulamaya gitmez. Kilit ekranı çalan parçayı gösterir. Parola kutusu boşken **▼** duraklatır, ◀ ▶ parça değiştirir.

![Kilit ekranı](img/lock.png)

**Ekranı kapat** ve Fn+C görüntüyü, [klavye ekiyle](installation.md#klavye-eki) arkasındaki ışığı da kapatır. Herhangi bir tuş ekranı geri açar; o tuş başka bir şey yapmaz.

**Oturumu kapatınca** müzik durur.

**Pil:** bu cihaz pil yüzdesini yazılıma bildirmez, Konsolos da bu yüzden bir sayı göstermez. Şarj durumunu karttaki ışıklardan izleyin.

### Ayarlar

**Ayarlar**'ı hızlı ayarlarda **Y** ile ya da ana ekranda **X** ile açılan listeden açın. **L** ve **R** bölümler arasında gezer.

**Görünüm.** Altı temadan birini ok tuşlarıyla seçip **A**'ya basın. Terminal ve retro konsol da içinde olmak üzere bütün ekranlar hemen değişir. Açık renkli olanlar Kâğıt ve Açık ahududu'dur.

![Görünüm](img/appearance.png)

**Ekran.** ▲ ▼ satır seçer, ◀ ▶ değerini değiştirir:

- **Parlaklık**, klavye ekiyle.
- **Ekran koruyucu:** Saat, Yıldızlar, Kod yağmuru ya da kapalı. **Koruyucu başlasın**, cihaza dokunulmadan ne kadar geçince çıkacağıdır; başta 5 dakikadır.
- **Ekran kapansın:** cihaza dokunulmadan ne kadar geçince ekranın kapanacağı. Başta hiçbir zaman kapanmaz.
- **Dönünce parola iste:** koruyucu başlayınca ya da ekran kapanınca cihazı kilitler.
- **Koruyucuyu şimdi göster** seçtiğiniz koruyucuyu gösterir.

Müzik, radyo ya da podcast çalarken koruyucu çıkmaz, ekran da kapanmaz. Duraklatınca süre baştan başlar. Cihaz kilitliyse müzik çalarken de süre işler.

![Ayarlar, Ekran bölümü](img/settings-screen.png)

**Ses.** Ses düzeyi, susturma ve sesin çıktığı aygıt.

## Bildirimler

![Bildirim](img/notification.png)

Çöken bir uygulama ya da bir topluluk uygulamasının iletisi gibi kısa haberler ekranın üstünde kısa bir şerit olarak görünür ve kendiliğinden kaybolur; dokunursanız hemen kapanır. Birkaç bildirim birden gelirse sırayla gösterilir.

Çöken uygulamanın üstünde ana ekranda **çöktü** yazar. Bir topluluk uygulamasının kapanmadan önce yazdıkları `~/.local/state/konsolos/apps/<id>.log` dosyasındadır.

Oyun oynarken bildirimler beklemeye alınır, oyundan çıkınca gösterilir. Yalnızca işlemci sıcaklığı gibi önemli uyarılar oyunun üstünde de görünür.

## Müzik ve video

![Müzik](img/music.png)

Ana ekranda **X** → **Müzik**. Müziklerinizi `~/Music`, videolarınızı `~/Videos` klasörüne koyun.

**Müzik.** **Kitaplık** bölümünde (L/R ile geçin) albümleriniz listelenir. Albüm adı olmayan dosyalar altlarında, **Albümsüz şarkılar** başlığındadır. **A** çalar, **X** sıraya ekler. Çalar ekranında:

| Tuş | Ne yapar |
|---|---|
| **A** | Çal / duraklat |
| **◀ ▶** | Önceki / sonraki parça |
| **▲ ▼** | Ses |
| **Y** | Kulaklık ya da hoparlör seç; parça kesilmez |

![Kitaplık](img/music-library.png)

Müzik siz başka uygulamaya geçince de çalmaya devam eder. ▲ ▼, hızlı ayarlardaki sesle aynı sesi değiştirir.

**Radyo.** **Radyo** bölümü internet radyolarını listeler; **A** seçili istasyonu çalar. Çalar'da istasyonun adı, istasyon gönderiyorsa çalan şarkı da görünür.

![Radyo](img/music-radio.png)

**Podcast.** **Podcast** bölümü abone olduğunuz podcast'leri listeler. **A** birini açar, bölümün üstünde **A** onu çalar.

![Podcast](img/music-podcast.png)

**Video.** **Video** bölümünde bir dosya seçip **A**. 

![Video](img/music-video.png)

| Tuş | Ne yapar |
|---|---|
| **A** | Oynat / duraklat |
| **◀ ▶** | 10 saniye geri / ileri |
| **L** / **R** | Önceki / sonraki bölüm (videoda bölüm varsa) |
| **X** | Altyazıyı değiştir |
| **▲ ▼** | Ses |
| **B** | Listeye dön |

## Pinler

![Pinler](img/pins.png)

Ana ekranda **X** → **Pinler**. Cihazın içindeki GPIO başlığını canlı gösterir: hangi pin giriş, hangisi çıkış, şu an 0 mı 1 mi.

- Ok tuşlarıyla bir pin seçin. **A** onu izlemeye alır; sağdaki çizgide değişimleri görürsünüz.
- **Y** pinin yönünü değiştirir (giriş / çıkış). Çıkışa almadan önce ne bağlı olduğunu soran bir onay çıkar. Çıkıştaki pinde **A** değerini değiştirir.
- **X** iç direnci seçer (yukarı çekme, aşağı çekme, yok).
- Kilitli pinleri cihazın kendisi kullanır; değiştirilemezler.

Paneli kapatınca çıkışa aldığınız pinler yeniden girişe döner.

**Veri yolu ve PWM** bölümünde **Y** bağlı I2C aygıtlarını tarar ve adreslerini gösterir. **UU** yazan adresleri cihazın kendi sürücüleri kullanıyordur.

![I2C taraması](img/pins-i2c.png)

## Mağaza

**Mağaza** (**Uygulamalar**'da, ana ekranda **X**) Debian'ın uygulamalarını ve paketlerini kurar. Üç bölümü vardır; **L** ve **R** ile gezilir.

![Mağaza](img/store.png)

- **Keşfet:** solda kategoriler, sağda uygulamalar. İlk kategori olan **Bu ekrana uygun**, 640x480'de rahat kullanılan terminal programlarını içerir.
- **Kurulu:** cihazdaki uygulamalar.
- **Güncellemeler:** yeni sürümü çıkan paketler. **A** sorduktan sonra hepsini kurar, **Y** yeniden bakar. Sistem → Güç → Güncelle de aynı listeyi açar.

Keşfet'te **X** arama kutusuna geçer. Arama Debian'ın bütün paketlerine bakar.

Bir uygulamayı seçince ne olduğu ve ne kadar indireceği yazar; **Kur** üstünde **A**'ya basın. Önce sorulur: sağ okla **Kur**'a geçip yeniden **A**'ya basın. Parola sorulursa oturum açarken yazdığınızı girin. Kurulum sürerken ekrandan çıkabilirsiniz. Bitince **Aç** uygulamayı başlatır; uygulama **Uygulamalar**'da da görünür.

Kaldırmak için **Uygulamalar**'da üstündeyken **START → Kaldır**'ı seçin ya da Mağaza'daki sayfasını açın. Başka paketlerin ya da Konsolos'un kullandığı paket kaldırılamaz; sayfada kimin kullandığı yazar.

Liste boşsa **Y** ile kataloğu indirin.

## Topluluk uygulamaları

![Uygulamalar](img/apps.png)

Başkalarının yazdığı küçük uygulamalar da **Uygulamalar**'dan (ana ekranda **X**) kurulur. Uygulamalar `.kpk` uzantılı tek bir dosya olarak gelir.

1. Paketi `~/Downloads` klasörüne koyun.
2. **Uygulamalar**'da **X**: indirilen paketler listelenir.
3. Paketi seçin. Kurmadan önce uygulamanın neye erişmek istediği gösterilir: internet, bildirim, dosyalar. Paketi güvendiğiniz birinin imzalayıp imzalamadığı da yazar; **imzasız · geliştirici**, pakete kimsenin kefil olmadığı anlamına gelir.

![İzin ekranı](img/app-permissions.png)

4. Onaylarsanız uygulama kurulur ve **Uygulamalar**'da görünür. **A** açar, **Y** ana ekrana koyar, **START → Kaldır** siler.

Topluluk uygulamaları kendi pencerelerinde, kabuktan ayrı çalışır. Biri çökerse yalnızca kendisi kapanır.

Kendi uygulamanızı yazmak için: [Uygulama geliştirme](../app-development.md).

## Oyun oynamak

Önce bir kez emülatör kurmanız gerekir: ana ekranda **6**'ya (Retro konsol), sonra **A**'ya basın ve **Temel sistemlerin hepsini kur**'u seçin. NES, SNES, Game Boy, Game Boy Advance, Mega Drive ve PlayStation için gerekenleri indirir. Öteki sistemler ve oyun kopyalama: [emulators.md](emulators.md).

![Emülatör listesi](img/emulators.png)

![Oyun listesi](img/retro-games.png)

Sonra ana ekranda **6** (Retro konsol) → sistem → oyun → **A**. Oyunu olan sistemler önde ve renklidir, ötekiler gridir.

Oyun sırasında **SELECT ve START'a birlikte** basınca oyun durur ve menü açılır:

![Oyun içi menü](img/retro-menu.png)

- **Durumu kaydet / yükle:** tam o anı saklar. Üç yuva vardır, ◀ ▶ ile seçilir.
- **Ses:** ◀ ▶ ile değiştirilir.
- **Hızlı ileri:** uzun konuşmaları geçmek için.
- **Disk:** birden çok diskli PlayStation oyunlarında görünür; ◀ ▶ ile diski seçip **A**'ya basın.
- **Oyun ayarları → Hareket:** *Akıcı* kaydırmaları yumuşatır, *Keskin* her kareyi olduğu gibi gösterir.
- **Oyun ayarları → Ölçek:** görüntünün ekrana nasıl yayılacağı.
- **Oyun ayarları → Tuşlar:** oyunun tuşları ve her birinin hangi tuşta olduğu. Değiştirmek için üstünde **A**'ya, sonra yeni tuşa basın.
- **Kaydet ve çık:** oyunu olduğu yerde bırakıp listeye döner.

Oyundayken SELECT'e kısa basmak oyuna gider. Konsoldan çıkıp ana ekrana dönmek için SELECT'i **basılı tutun**.

## Bir şey ters giderse

**Ekran karardı.** Bir tuşa basın; "Ekranı kapat" seçilmiş olabilir. Açılmazsa klavyedeki Fn birleşimlerinden biri ekranı donanımdan kapatıyor, aynı tuşa yeniden basın.

**Arkadaki düğmeye basınca klavye sustu.** İki düğmeden sağdaki (RESET) klavyeyi yeniden başlatır. Art arda iki kez basılırsa tuşlar çalışmaz olur; Konsolos 15 saniye içinde geri getirir.

**Bir uygulama takıldı.** SELECT'i basılı tutup ana ekrana dönün. Sistem → İşlemler'den durdurabilirsiniz.

**Wi-Fi parolasını yanlış yazdım.** Aynı ağı seçip yeniden deneyin; yanlış parola saklanmaz.

**Servis başlatmak istedim, "Yetki gerekiyor" dedi.** Kurulum bu izni `sudo` grubundaki kullanıcıya, cihazın başındayken verir. Kullanıcınız bu grupta değilse terminalden `sudo systemctl restart SERVİS` yazabilirsiniz.

**Arayüz İngilizce açıldı.** Dil, cihazın sistem dilinden gelir; Türkçe dışındaki bütün dillerde arayüz İngilizcedir. Türkçe için `sudo dpkg-reconfigure locales` ile `tr_TR.UTF-8`'i seçip cihazı yeniden başlatın.

**Konsolda sistem ya da oyun görünmüyor.** [Oyunlar sayfasındaki](emulators.md#oyunum-görünmüyor) listeye bakın.

**Giriş ekranı hiç gelmiyor.** Başka bir bilgisayardan SSH ile bağlanın ya da Ctrl+Alt+F2 ile metin konsoluna geçin, Konsolos klasöründe şunu çalıştırın; cihaz eski masaüstüne döner:

```bash
sudo scripts/uninstall.sh
```

## Sınırlar

- **Pil yüzdesi** yok; cihaz bunu yazılıma bildirmiyor.
- **Ses kartı** olarak yalnızca HDMI görünür; cihazda ayrı bir ses çıkışı bulunmuyor.
- **Nintendo 64, Dreamcast, PSP** oyunları açılır, ama ağır sahnelerde kare atlanabilir. Kurulumları cihazda derleme ister ([ayrıntısı](emulators.md#nintendo-64-dreamcast-ve-psp)).
- Windows paylaşımları (SMB) Dosyalar'da görünmez; yalnızca SSH ile erişilen bilgisayarlar bağlanır.
