#pragma once

class QCoreApplication;

// PT35_LANG veya sistem yereline göre çeviriyi yükler.
// Türkçe kaynak dildir, bu yüzden yükleme yapılmaz. Uygulama kataloğu
// yoksa ya da boşsa arayüz Türkçe kalır ve varsayılan QLocale Türkçe olur.
void installTranslations(QCoreApplication *app);
