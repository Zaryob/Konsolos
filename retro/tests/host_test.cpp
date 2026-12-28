// Runs CoreHost with the test core, without Qt.
#include "atomic_file.h"
#include "core_host.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FAILED: %s (line %d)\n", #c, __LINE__); return 1; } } while (0)

namespace fs = std::filesystem;

int main(int argc, char **argv)
{
    CHECK(argc == 2);

    // Disc control is on only in this test.
    setenv("KONSOLOS_TEST_DISKS", "1", 1);

    std::error_code ec;
    const fs::path dir = fs::path(fs::temp_directory_path(ec)) / "konsolos_host_test";
    CHECK(!ec);
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    CHECK(fs::is_directory(dir));

    // Atomic write: contents, no temporary file left behind, and the error path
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

    // A buffer that never published a frame: copyLatest is false
    konsolos::TripleBuffer emptyBuffer;
    konsolos::VideoFrame never;
    CHECK(!emptyBuffer.copyLatest(never));

    konsolos::CoreHost host;
    std::string err;
    host.setDirectories(dir.string(), dir.string());
    CHECK(host.loadCore(argv[1], &err));
    CHECK(host.loadGame("", &err));  // no game
    CHECK(host.avInfo().geometry.base_width == 256);

    // Core options (v2 model)
    auto opts = host.coreOptions();
    CHECK(opts.size() == 1);
    CHECK(opts[0].key == "konsolos_test_color");
    CHECK(opts[0].desc == "Zemin rengi");
    CHECK(opts[0].category == "konsolos_test_cat");
    CHECK(opts[0].values.size() == 2);
    CHECK(opts[0].values[0].value == "blue" && opts[0].values[0].label == "Blue");
    CHECK(opts[0].values[1].value == "green" && opts[0].values[1].label == "Green");
    CHECK(opts[0].defaultValue == "blue");
    CHECK(opts[0].current == "blue");

    auto cats = host.coreOptionCategories();
    CHECK(cats.size() == 1);
    CHECK(cats[0].key == "konsolos_test_cat" && cats[0].desc == "Display");

    // Input descriptors
    auto descs = host.inputDescriptors();
    CHECK(descs.size() == 2);
    CHECK(descs[0].id == RETRO_DEVICE_ID_JOYPAD_A && descs[0].description == "Jump");
    CHECK(descs[1].id == RETRO_DEVICE_ID_JOYPAD_B && descs[1].description == "Run");

    konsolos::VideoFrame f;
    for (int i = 0; i < 120; ++i) host.runFrame();
    CHECK(host.video().takeLatest(f));
    CHECK(f.width == 256 && f.height == 240);
    CHECK(f.pixels[0] == 119);               // counter
    CHECK(f.pixels[50] == 0x000020ff);        // blue background
    CHECK(!host.video().takeLatest(f));      // no new frame

    // Sound: 120 frames × 534 samples ≈ 64 080 (a half-second buffer holds 24 000 frames)
    int16_t buf[2 * 4096];
    size_t total = 0, n;
    host.runFrame();
    while ((n = host.drainAudio(buf, 4096)) > 0) total += n;
    CHECK(total > 0);

    // Input: A pressed
    host.setButton(RETRO_DEVICE_ID_JOYPAD_A, true);
    host.runFrame();
    CHECK(host.video().takeLatest(f) && f.pixels[1] == 0x00ff0000);
    host.setButton(RETRO_DEVICE_ID_JOYPAD_A, false);

    // Invalid option requests are refused
    CHECK(!host.setOption("yok_boyle_anahtar", "blue"));
    CHECK(!host.setOption("konsolos_test_color", "red"));
    CHECK(host.options().size() == 1);
    CHECK(host.options().at("konsolos_test_color") == "blue");
    CHECK(host.coreOptions()[0].current == "blue");

    // Core option: a pending value shows in the interface at once
    CHECK(host.options().at("konsolos_test_color") == "blue");
    CHECK(host.setOption("konsolos_test_color", "green"));
    CHECK(host.options().at("konsolos_test_color") == "green");
    CHECK(host.coreOptions()[0].current == "green");
    host.runFrame();
    CHECK(host.video().takeLatest(f) && f.pixels[50] == 0x0000a000);

    // Save state
    auto state = host.saveState();
    uint32_t saved = f.pixels[0] + 1;
    for (int i = 0; i < 30; ++i) host.runFrame();
    CHECK(host.loadState(state));
    host.runFrame();
    CHECK(host.video().takeLatest(f) && f.pixels[0] == saved);

    // Support for states: the test core reports no limits
    CHECK(host.stateSupported());
    CHECK(host.serializationQuirks() == 0);

    // copyLatest does not consume the frame; takeLatest returns the same one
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

    // Frame queue: frames come out in order, and at most four pile up
    for (int i = 0; i < 6; ++i) host.runFrame();
    const std::vector<konsolos::VideoFrame> queued = host.video().takeFrames();
    CHECK(queued.size() == konsolos::TripleBuffer::kQueueSize);
    CHECK(queued.back().serial == taken.serial + 6);
    CHECK(queued.front().serial + 3 == queued.back().serial);
    CHECK(host.video().takeFrames().empty());

    // SRAM: missing file, writing, detecting changes
    const std::string sram = (dir / "test.srm").string();
    CHECK(!host.readSram(sram));                 // no such file
    CHECK(host.writeSram(sram));
    CHECK(host.readSram(sram));
    CHECK(host.writeSramIfChanged(sram) == konsolos::CoreHost::SramWrite::Unchanged);

    host.setButton(RETRO_DEVICE_ID_JOYPAD_A, true);
    host.runFrame();
    host.setButton(RETRO_DEVICE_ID_JOYPAD_A, false);
    CHECK(host.writeSramIfChanged(sram) == konsolos::CoreHost::SramWrite::Written);
    CHECK(host.writeSramIfChanged(sram) == konsolos::CoreHost::SramWrite::Unchanged);

    // Disc control: three images, labels, inserting and ejecting
    CHECK(host.diskCount() == 3u);
    CHECK(host.diskIndex() == 0u);
    CHECK(host.diskLabel(0) == "Konsolos Disk 1");
    CHECK(host.diskLabel(1) == "Konsolos Disk 2");
    CHECK(host.diskLabel(2) == "Disk 3");     // no label: a name with the index
    CHECK(host.selectDisk(2));
    CHECK(host.diskIndex() == 2u);
    CHECK(!host.selectDisk(7));               // out of range
    CHECK(host.diskIndex() == 2u);
    CHECK(host.selectDisk(0));
    CHECK(host.diskIndex() == 0u);

    host.unload();
    // The map of the address space some cores hand out.
    {
        ::setenv("KONSOLOS_TEST_MAP", "1", 1);
        konsolos::CoreHost mapped;
        std::string why;
        CHECK(mapped.loadCore(argv[1], &why) && mapped.loadGame("", &why));
        ::unsetenv("KONSOLOS_TEST_MAP");
        CHECK(mapped.hasMemoryMap());
        size_t size = 0, run = 0;
        const uint8_t *ram = mapped.memoryPointer(RETRO_MEMORY_SYSTEM_RAM, &size);
        const uint8_t *sram = mapped.memoryPointer(RETRO_MEMORY_SAVE_RAM, &size);
        CHECK(ram && sram && size == 8192);
        CHECK(mapped.mappedMemory(0x0010, &run) == ram + 0x10 && run == 0x7f0);
        CHECK(mapped.mappedMemory(0x1810, &run) == ram + 0x10 && run == 0x7f0);
        CHECK(mapped.mappedMemory(0x6005, &run) == sram + 16 + 5 && run == 0xfb);
        CHECK(mapped.mappedMemory(0x6105, &run) == sram + 16 + 5);
        CHECK(mapped.mappedMemory(0x6205, &run) == sram + 16 + 0x105);
        CHECK(mapped.mappedMemory(0x10001, &run) == sram + 1 && run == 0x3f);
        CHECK(mapped.mappedMemory(0x10040, &run) == nullptr);
        CHECK(mapped.mappedMemory(0x4000, &run) == nullptr);
    }

    std::printf("host_test: ok (%zu sound frames)\n", total);
    return 0;
}
