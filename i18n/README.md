# Çeviriler

Arayüzün kaynak dili Türkçedir. Metinler kodun içinde Türkçe yazılır ve `qsTr()`
(QML) ya da `tr()` (C++) ile işaretlenir. Çeviriler gettext `.po` dosyalarındadır;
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
PT35_LANG=de build/cmake/shell/pt35-shell
```

`PT35_LANG` verilmezse sistem yereli kullanılır. Kaynak dil Türkçe olduğu için
`tr` seçildiğinde hiçbir çeviri yüklenmez.

## Notlar

- `%1`, `%2` gibi yer tutucuları çeviride aynen koruyun.
- `msgctxt` metnin geldiği QML dosyasını ya da C++ sınıfını gösterir; değiştirmeyin.
- Derleme sırasında `.po` dosyaları `.qm`e çevrilip programın içine gömülür.
