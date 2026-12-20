// CoreHost'u Qt olmadan, test çekirdeğiyle çalıştırır.
#include "core_host.h"
#include <cstdio>
#include <cstdlib>
#include <string>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "BAŞARISIZ: %s (satır %d)\n", #c, __LINE__); return 1; } } while (0)

int main(int argc, char **argv)
{
    CHECK(argc == 2);
    pt35::CoreHost host;
    std::string err;
    host.setDirectories("/tmp", "/tmp");
    CHECK(host.loadCore(argv[1], &err));
    CHECK(host.loadGame("", &err));  // oyunsuz
    CHECK(host.avInfo().geometry.base_width == 256);

    // Çekirdek ayarları (v2 modeli)
    auto opts = host.coreOptions();
    CHECK(opts.size() == 1);
    CHECK(opts[0].key == "pt35_test_color");
    CHECK(opts[0].desc == "Zemin rengi");
    CHECK(opts[0].category == "pt35_test_cat");
    CHECK(opts[0].values.size() == 2);
    CHECK(opts[0].values[0].value == "mavi" && opts[0].values[0].label == "Mavi");
    CHECK(opts[0].values[1].value == "yesil" && opts[0].values[1].label == "Yeşil");
    CHECK(opts[0].defaultValue == "mavi");
    CHECK(opts[0].current == "mavi");

    auto cats = host.coreOptionCategories();
    CHECK(cats.size() == 1);
    CHECK(cats[0].key == "pt35_test_cat" && cats[0].desc == "Görüntü");

    // Girdi tanımlayıcıları
    auto descs = host.inputDescriptors();
    CHECK(descs.size() == 2);
    CHECK(descs[0].id == RETRO_DEVICE_ID_JOYPAD_A && descs[0].description == "Zıpla");
    CHECK(descs[1].id == RETRO_DEVICE_ID_JOYPAD_B && descs[1].description == "Koş");

    pt35::VideoFrame f;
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
    CHECK(!host.setOption("pt35_test_color", "kirmizi"));
    CHECK(host.options().size() == 1);
    CHECK(host.options().at("pt35_test_color") == "mavi");
    CHECK(host.coreOptions()[0].current == "mavi");

    // Çekirdek ayarı: bekleyen değer arayüzde hemen görünür
    CHECK(host.options().at("pt35_test_color") == "mavi");
    CHECK(host.setOption("pt35_test_color", "yesil"));
    CHECK(host.options().at("pt35_test_color") == "yesil");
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

    // SRAM atomik yazım ve geri okuma
    const std::string sram = "/tmp/pt35_test.srm";
    std::remove(sram.c_str());
    CHECK(host.writeSram(sram));
    CHECK(host.readSram(sram));

    host.unload();
    std::printf("host_test: tamam (%zu ses karesi)\n", total);
    return 0;
}
