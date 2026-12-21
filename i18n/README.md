# Çeviriler

Arayüzün kaynak dili Türkçedir. Metinler kodun içinde Türkçe yazılır ve `qsTr()`
(QML), `tr()` ya da `QCoreApplication::translate("Bağlam", "…")` (C++) ile
işaretlenir. Çeviriler gettext `.po` dosyalarındadır;
Qt'nin `.ts` biçimi yalnızca ara çıktıdır, elle düzenlenmez.

## Yeni dil ekleme

```sh
cp i18n/konsolos.pot i18n/de.po
```

Başlıktaki `Language: de` satırını doldurun (çoğul biçim gerekiyorsa
`Plural-Forms` satırını da). Dosyayı Poedit ya da başka bir gettext aracıyla
çevirin, sonra yeniden derleyin.

## Güncelleme

Kodda metin değiştiğinde:

```sh
scripts/i18n-guncelle.sh
```

Betik `i18n/konsolos.pot` dosyasını kaynaktan yeniler ve her `.po` dosyasını
`msgmerge` ile (yoksa `lconvert` + `lupdate` ile) günceller. Ardından her dil
için çevrilmiş/çevrilmemiş metin sayısını yazar.

## Deneme

```sh
KONSOLOS_LANG=de build/cmake/shell/konsolos-shell
```

`KONSOLOS_LANG` verilmezse sistem yereli kullanılır. Kaynak dil Türkçe olduğu için
`tr` seçildiğinde hiçbir çeviri yüklenmez.

## Qt başlık satırları

Qt'nin `.po` dosyasını doğru okuması için başlıkta `"X-Qt-Contexts: true\n"` ve
`"X-Language: <dil>\n"` satırları bulunmalıdır: ilki olmadan `msgctxt "Bağlam|"`
değeri olduğu gibi bağlam sayılır ve hiçbir çeviri eşleşmez, ikincisi olmadan
çoğul biçimler tek biçime düşer. Derleme (`cmake/KonsolosPrepPo.cmake`) ve
`scripts/i18n-guncelle.sh` bu satırları eksikse ekler; `msgctxt` değerlerini
değiştirmeyin, biçim `Bağlam|` olarak kalır.

## Kod yazarken

- `smTr("…")` gibi kendi sarmalayıcınızı yazmayın: tarayıcı içindeki metni görmez,
  metin hep Türkçe kalır.
- Kararı çevrilmiş metne bakarak vermeyin (`text === "kapalı"`); ayrı bir bayrak kullanın.
- Yüzdeyi `qsTr("%%1").arg(n)` ile yazın: Türkçede %5, İngilizcede 5% görünür.

## Notlar

- `%1`, `%2` gibi yer tutucuları çeviride aynen koruyun.
- `msgctxt` metnin geldiği QML dosyasını ya da C++ sınıfını gösterir; değiştirmeyin.
- Derleme sırasında `.po` dosyaları `.qm`e çevrilip programın içine gömülür.
