// CoreHost'u Qt olmadan, test çekirdeğiyle çalıştırır.
#include "atomic_file.h"
#include "core_host.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "BAŞARISIZ: %s (satır %d)\n", #c, __LINE__); return 1; } } while (0)

namespace fs = std::filesystem;

int main(int argc, char **argv)
{
    CHECK(argc == 2);

    // Disk denetimi yalnızca bu testte açılır.
    setenv("KONSOLOS_TEST_DISKS", "1", 1);

    std::error_code ec;
    const fs::path dir = fs::path(fs::temp_directory_path(ec)) / "konsolos_host_test";
    CHECK(!ec);
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    CHECK(fs::is_directory(dir));

    // Atomik yazım: içerik, artık geçici dosya yokluğu ve hata yolu
    const fs::path atomicPath = dir / "atomic.bin";
    const unsigned char payload[5] = {1, 2, 3, 4, 5};
    std::string ferr;
    CHECK(konsolos::writeFileAtomic(atomicPath.string(), payload, sizeof payload, &ferr));
    std::vector<uint8_t> roundTrip;
    CHECK(konsolos::readFile(atomicPath.string(), roundTrip, &ferr));
    CHECK(roundTrip.size() == sizeof payload);
    CHECK(std::memcmp(roundTrip.data(), payload, sizeof payload) == 0);
    bool tmpLeft = false;
    for (const auto &e : fs::directory_iterator(dir))
        if (e.path().filename().string().find(".tmp.") != std::string::npos)
            tmpLeft = true;
    CHECK(!tmpLeft);

    const fs::path missingDir = dir / "yok";
    CHECK(!konsolos::writeFileAtomic((missingDir / "x.bin").string(), payload, sizeof payload, &ferr));
    CHECK(!fs::exists(missingDir));

    // Hiç kare yayınlanmamış tampon: copyLatest false
    konsolos::TripleBuffer emptyBuffer;
    konsolos::VideoFrame never;
    CHECK(!emptyBuffer.copyLatest(never));

    konsolos::CoreHost host;
    std::string err;
    host.setDirectories(dir.string(), dir.string());
    CHECK(host.loadCore(argv[1], &err));
    CHECK(host.loadGame("", &err));  // oyunsuz
    CHECK(host.avInfo().geometry.base_width == 256);

    // Çekirdek ayarları (v2 modeli)
    auto opts = host.coreOptions();
    CHECK(opts.size() == 1);
    CHECK(opts[0].key == "konsolos_test_color");
    CHECK(opts[0].desc == "Zemin rengi");
    CHECK(opts[0].category == "konsolos_test_cat");
    CHECK(opts[0].values.size() == 2);
    CHECK(opts[0].values[0].value == "mavi" && opts[0].values[0].label == "Mavi");
    CHECK(opts[0].values[1].value == "yesil" && opts[0].values[1].label == "Yeşil");
    CHECK(opts[0].defaultValue == "mavi");
    CHECK(opts[0].current == "mavi");

    auto cats = host.coreOptionCategories();
    CHECK(cats.size() == 1);
    CHECK(cats[0].key == "konsolos_test_cat" && cats[0].desc == "Görüntü");

    // Girdi tanımlayıcıları
    auto descs = host.inputDescriptors();
    CHECK(descs.size() == 2);
    CHECK(descs[0].id == RETRO_DEVICE_ID_JOYPAD_A && descs[0].description == "Zıpla");
    CHECK(descs[1].id == RETRO_DEVICE_ID_JOYPAD_B && descs[1].description == "Koş");

    konsolos::VideoFrame f;
    for (int i = 0; i < 120; ++i) host.runFrame();
    CHECK(host.video().takeLatest(f));
    CHECK(f.width == 256 && f.height == 240);
    CHECK(f.pixels[0] == 119);               // sayaç
    CHECK(f.pixels[5] == 0x000020ff);        // mavi zemin
    CHECK(!host.video().takeLatest(f));      // yeni kare yok

    // Ses: 120 kare × 534 örnek ≈ 64 080 (yarım saniyelik tampon 24 000 kare tutar)
    int16_t buf[2 * 4096];
    size_t total = 0, n;
    host.runFrame();
    while ((n = host.drainAudio(buf, 4096)) > 0) total += n;
    CHECK(total > 0);

    // Giriş: A basılı
    host.setButton(RETRO_DEVICE_ID_JOYPAD_A, true);
    host.runFrame();
    CHECK(host.video().takeLatest(f) && f.pixels[1] == 0x00ff0000);
    host.setButton(RETRO_DEVICE_ID_JOYPAD_A, false);

    // Geçersiz ayar istekleri reddedilir
    CHECK(!host.setOption("yok_boyle_anahtar", "mavi"));
    CHECK(!host.setOption("konsolos_test_color", "kirmizi"));
    CHECK(host.options().size() == 1);
    CHECK(host.options().at("konsolos_test_color") == "mavi");
    CHECK(host.coreOptions()[0].current == "mavi");

    // Çekirdek ayarı: bekleyen değer arayüzde hemen görünür
    CHECK(host.options().at("konsolos_test_color") == "mavi");
    CHECK(host.setOption("konsolos_test_color", "yesil"));
    CHECK(host.options().at("konsolos_test_color") == "yesil");
    CHECK(host.coreOptions()[0].current == "yesil");
    host.runFrame();
    CHECK(host.video().takeLatest(f) && f.pixels[5] == 0x0000a000);

    // Durum kaydı
    auto state = host.saveState();
    uint32_t saved = f.pixels[0] + 1;
    for (int i = 0; i < 30; ++i) host.runFrame();
    CHECK(host.loadState(state));
    host.runFrame();
    CHECK(host.video().takeLatest(f) && f.pixels[0] == saved);

    // Durum desteği: test çekirdeği sınırlama bildirmez
    CHECK(host.stateSupported());
    CHECK(host.serializationQuirks() == 0);

    // copyLatest kareyi tüketmez; takeLatest aynı kareyi verir
    host.runFrame();
    konsolos::VideoFrame copied;
    CHECK(host.video().copyLatest(copied));
    CHECK(copied.width == 256 && copied.height == 240);
    konsolos::VideoFrame taken;
    CHECK(host.video().takeLatest(taken));
    CHECK(taken.serial == copied.serial);
    konsolos::VideoFrame again;
    CHECK(host.video().copyLatest(again));
    CHECK(again.width == 256 && again.height == 240);

    // Kare kuyruğu: her kare sırayla alınır, en fazla dört kare birikir
    for (int i = 0; i < 6; ++i) host.runFrame();
    const std::vector<konsolos::VideoFrame> queued = host.video().takeFrames();
    CHECK(queued.size() == konsolos::TripleBuffer::kQueueSize);
    CHECK(queued.back().serial == taken.serial + 6);
    CHECK(queued.front().serial + 3 == queued.back().serial);
    CHECK(host.video().takeFrames().empty());

    // SRAM: eksik dosya, yazma, değişiklik algılama
    const std::string sram = (dir / "test.srm").string();
    CHECK(!host.readSram(sram));                 // dosya yok
    CHECK(host.writeSram(sram));
    CHECK(host.readSram(sram));
    CHECK(host.writeSramIfChanged(sram) == konsolos::CoreHost::SramWrite::Unchanged);

    host.setButton(RETRO_DEVICE_ID_JOYPAD_A, true);
    host.runFrame();
    host.setButton(RETRO_DEVICE_ID_JOYPAD_A, false);
    CHECK(host.writeSramIfChanged(sram) == konsolos::CoreHost::SramWrite::Written);
    CHECK(host.writeSramIfChanged(sram) == konsolos::CoreHost::SramWrite::Unchanged);

    // Disk denetimi: üç görüntü, etiketler, takma/çıkarma
    CHECK(host.diskCount() == 3u);
    CHECK(host.diskIndex() == 0u);
    CHECK(host.diskLabel(0) == "Konsolos Disk 1");
    CHECK(host.diskLabel(1) == "Konsolos Disk 2");
    CHECK(host.diskLabel(2) == "Disk 3");     // etiket yok: sıra adı
    CHECK(host.selectDisk(2));
    CHECK(host.diskIndex() == 2u);
    CHECK(!host.selectDisk(7));               // aralık dışı
    CHECK(host.diskIndex() == 2u);
    CHECK(host.selectDisk(0));
    CHECK(host.diskIndex() == 0u);

    host.unload();
    std::printf("host_test: tamam (%zu ses karesi)\n", total);
    return 0;
}
