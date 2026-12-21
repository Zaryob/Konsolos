// konsolos-retro: dayanıklı dosya yazımı (Qt'ye bağımlı değil).
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace konsolos {

// `size` baytı `path` konumuna dayanıklı biçimde yazar: aynı dizinde
// pid ekli geçici dosya, kısa yazma/EINTR döngüsü, fsync(dosya), close,
// `path` üzerine rename, ardından dizin fsync'i. Hata olursa geçici dosya
// silinir ve false döner; `path` hiçbir zaman yarım kalmaz.
bool writeFileAtomic(const std::string &path, const void *data, size_t size,
                     std::string *error = nullptr);

// Dosyanın tamamını okur; hata olursa out temizlenir ve false döner.
bool readFile(const std::string &path, std::vector<uint8_t> &out,
              std::string *error = nullptr);

} // namespace konsolos
