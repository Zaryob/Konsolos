// fceumm_test: runs the real FCEUmm libretro core against a generated NES ROM.
#include "core_host.h"
#include "nes_rom.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "BAŞARISIZ: %s (satır %d)\n", #c, __LINE__); return 1; } } while (0)

namespace {

unsigned red(uint32_t p) { return (p >> 16) & 0xFFu; }
unsigned blue(uint32_t p) { return p & 0xFFu; }

uint32_t centrePixel(const konsolos::VideoFrame &f)
{
    return f.pixels[(f.height / 2) * f.width + (f.width / 2)];
}

} // namespace

int main(int argc, char **argv)
{
    CHECK(argc == 2);

    const std::filesystem::path tmp = std::filesystem::temp_directory_path();
    const std::filesystem::path romPath = tmp / "konsolos_test.nes";

    const std::vector<uint8_t> rom = konsolos_test_nes_rom();
    {
        std::ofstream out(romPath, std::ios::binary | std::ios::trunc);
        CHECK(out.good());
        out.write(reinterpret_cast<const char *>(rom.data()),
                  static_cast<std::streamsize>(rom.size()));
        CHECK(out.good());
    }

    konsolos::CoreHost host;
    std::string err;
    host.setDirectories(tmp.string(), tmp.string());
    CHECK(host.loadCore(argv[1], &err));
    CHECK(host.loadGame(romPath.string(), &err));

    const retro_system_info &si = host.systemInfo();
    std::printf("çekirdek: %s %s\n", si.library_name, si.library_version);

    const retro_system_av_info &av = host.avInfo();
    std::printf("av: %ux%u, %.3f fps, %.1f Hz\n",
                av.geometry.base_width, av.geometry.base_height,
                av.timing.fps, av.timing.sample_rate);

    // 120 frames without input: backdrop must be palette[$21] (light blue).
    konsolos::VideoFrame frame;
    for (int i = 0; i < 120; ++i)
        host.runFrame();
    CHECK(host.video().takeLatest(frame));
    CHECK(frame.width == 256);
    CHECK(frame.height == 224 || frame.height == 240);
    CHECK(frame.pixels.size() >= static_cast<std::size_t>(frame.width) * frame.height);

    uint32_t px = centrePixel(frame);
    std::printf("merkez piksel (A yok): %08x r=%u b=%u\n",
                static_cast<unsigned>(px), red(px), blue(px));
    CHECK(blue(px) > red(px) + 40);

    // Hold A: program writes palette[$16] (red).
    host.setButton(RETRO_DEVICE_ID_JOYPAD_A, true);
    for (int i = 0; i < 10; ++i)
        host.runFrame();
    CHECK(host.video().takeLatest(frame));
    px = centrePixel(frame);
    std::printf("merkez piksel (A var): %08x r=%u b=%u\n",
                static_cast<unsigned>(px), red(px), blue(px));
    CHECK(red(px) > blue(px) + 40);

    // Release A: back to light blue.
    host.setButton(RETRO_DEVICE_ID_JOYPAD_A, false);
    for (int i = 0; i < 10; ++i)
        host.runFrame();
    CHECK(host.video().takeLatest(frame));
    px = centrePixel(frame);
    std::printf("merkez piksel (A yok): %08x r=%u b=%u\n",
                static_cast<unsigned>(px), red(px), blue(px));
    CHECK(blue(px) > red(px) + 40);

    // Audio must have been produced during the run.
    int16_t audio[2 * 4096];
    std::size_t total = 0, got;
    while ((got = host.drainAudio(audio, 4096)) > 0)
        total += got;
    std::printf("ses: %zu kare\n", total);
    CHECK(total > 0);

    // Save state, advance, then restore.
    const std::vector<uint8_t> state = host.saveState();
    CHECK(!state.empty());
    for (int i = 0; i < 30; ++i)
        host.runFrame();
    CHECK(host.loadState(state));

    // Report options and input descriptors.
    const std::vector<konsolos::CoreOption> opts = host.coreOptions();
    std::printf("çekirdek seçenekleri: %zu\n", opts.size());
    for (const konsolos::CoreOption &o : opts)
        std::printf("  %s = %s\n", o.key.c_str(), o.current.c_str());

    const std::vector<konsolos::InputDescriptor> descs = host.inputDescriptors();
    std::printf("giriş tanımlayıcıları: %zu\n", descs.size());

    host.unload();
    std::printf("fceumm_test: tamam\n");
    return 0;
}
