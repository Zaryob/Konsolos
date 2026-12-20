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

    // Çekirdek ayarı
    CHECK(host.options().at("pt35_test_color") == "mavi");
    host.setOption("pt35_test_color", "yesil");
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
