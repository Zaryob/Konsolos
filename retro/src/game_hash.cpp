#include "game_hash.h"

#include <rcheevos/rc_consoles.h>
#include <rcheevos/rc_hash.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <vector>

#ifdef KONSOLOS_HAVE_CHDR
#include <libchdr/chd.h>
#endif

namespace konsolos {

namespace {

rc_hash_cdreader g_files;   // the library's own reader, for .cue, .iso and .bin

#ifdef KONSOLOS_HAVE_CHDR

constexpr uint32_t kFrameBytes = 2352 + 96;   // a sector and its subcode, as CHD keeps them
constexpr uint32_t kTrackPadding = 4;         // every track starts at a multiple of this

struct ChdTrack {
    chd_file *file = nullptr;
    uint32_t hunkFrames = 0;
    uint32_t firstFrame = 0;     // in the file
    uint32_t firstSector = 0;    // on the disc
    uint32_t frames = 0;
    uint32_t header = 0;         // bytes before the data of a sector
    std::vector<uint8_t> hunk;
    uint32_t loaded = UINT32_MAX;

    ~ChdTrack()
    {
        if (file)
            chd_close(file);
    }

    const uint8_t *frame(uint32_t index)
    {
        index += firstFrame;
        const uint32_t number = index / hunkFrames;
        if (number != loaded) {
            if (chd_read(file, number, hunk.data()) != CHDERR_NONE)
                return nullptr;
            loaded = number;
        }
        return hunk.data() + size_t(index % hunkFrames) * kFrameBytes;
    }
};

struct TrackInfo {
    int number = 0;
    bool audio = false;
    bool raw = false;            // whole sectors of 2352 bytes
    uint32_t firstFrame = 0;
    uint32_t firstSector = 0;
    uint32_t frames = 0;
};

std::vector<TrackInfo> tracksOf(chd_file *file)
{
    std::vector<TrackInfo> tracks;
    uint32_t frame = 0;
    uint32_t sector = 0;
    for (uint32_t i = 0; i < 99; ++i) {
        char text[256] = {};
        char type[32] = {}, sub[32] = {}, gapType[32] = {}, gapSub[32] = {};
        int number = 0, frames = 0, gap = 0, after = 0;
        uint32_t length = 0;
        if (chd_get_metadata(file, CDROM_TRACK_METADATA2_TAG, i, text, sizeof text - 1, &length, nullptr, nullptr)
            == CHDERR_NONE) {
            if (std::sscanf(text, "TRACK:%d TYPE:%31s SUBTYPE:%31s FRAMES:%d PREGAP:%d PGTYPE:%31s PGSUB:%31s POSTGAP:%d",
                            &number, type, sub, &frames, &gap, gapType, gapSub, &after) != 8)
                break;
        } else if (chd_get_metadata(file, CDROM_TRACK_METADATA_TAG, i, text, sizeof text - 1, &length, nullptr, nullptr)
                   == CHDERR_NONE) {
            if (std::sscanf(text, "TRACK:%d TYPE:%31s SUBTYPE:%31s FRAMES:%d", &number, type, sub, &frames) != 4)
                break;
        } else {
            break;
        }
        if (frames <= 0 || gap < 0)
            break;
        // A gap that is in the file belongs to the frames; one that is not still counts on the disc.
        const bool gapInFile = gapType[0] == 'V';
        TrackInfo track;
        track.number = number;
        track.audio = std::strcmp(type, "AUDIO") == 0;
        track.raw = std::strstr(type, "RAW") != nullptr;
        track.firstFrame = frame + (gapInFile ? uint32_t(gap) : 0);
        track.firstSector = sector + uint32_t(gap);
        track.frames = uint32_t(frames) - (gapInFile ? std::min(uint32_t(gap), uint32_t(frames)) : 0);
        tracks.push_back(track);
        sector = track.firstSector + track.frames;
        frame += (uint32_t(frames) + kTrackPadding - 1) / kTrackPadding * kTrackPadding;
    }
    return tracks;
}

ChdTrack *openChd(const char *path, uint32_t wanted)
{
    chd_file *file = nullptr;
    if (chd_open(path, CHD_OPEN_READ, nullptr, &file) != CHDERR_NONE)
        return nullptr;
    auto track = new ChdTrack;
    track->file = file;
    const chd_header *header = chd_get_header(file);
    track->hunkFrames = header ? header->hunkbytes / kFrameBytes : 0;
    if (track->hunkFrames > 0 && track->hunkFrames < 4096 && header->hunkbytes % kFrameBytes == 0) {
        track->hunk.resize(header->hunkbytes);
        const std::vector<TrackInfo> tracks = tracksOf(file);
        const TrackInfo *found = nullptr;
        for (const TrackInfo &t : tracks) {
            const bool take = wanted == RC_HASH_CDTRACK_FIRST_DATA ? !found && !t.audio
                            : wanted == RC_HASH_CDTRACK_LAST ? true
                            : wanted == RC_HASH_CDTRACK_LARGEST ? !found || t.frames > found->frames
                                                                : uint32_t(t.number) == wanted;
            if (take)
                found = &t;
        }
        if (found) {
            track->firstFrame = found->firstFrame;
            track->firstSector = found->firstSector;
            track->frames = found->frames;
            if (found->raw) {
                // The sixteenth byte says which kind of sector it is; the second has eight more bytes.
                const uint8_t *first = track->frame(0);
                track->header = first && first[15] == 2 ? 24 : 16;
            }
            return track;
        }
    }
    delete track;
    return nullptr;
}

size_t readChd(ChdTrack &track, uint32_t sector, uint8_t *out, size_t bytes)
{
    size_t done = 0;
    while (done < bytes) {
        if (sector < track.firstSector || sector - track.firstSector >= track.frames)
            break;
        const uint8_t *frame = track.frame(sector - track.firstSector);
        if (!frame)
            break;
        const size_t part = std::min<size_t>(bytes - done, 2048);
        std::memcpy(out + done, frame + track.header, part);
        done += part;
        ++sector;
    }
    return done;
}

#endif

struct Track {
    void *file = nullptr;        // of the library's own reader
#ifdef KONSOLOS_HAVE_CHDR
    ChdTrack *chd = nullptr;
#endif
};

bool endsWithChd(const char *path)
{
    std::string end(path);
    end = end.size() > 4 ? end.substr(end.size() - 4) : std::string();
    std::transform(end.begin(), end.end(), end.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return end == ".chd";
}

void *openTrack(const char *path, uint32_t wanted)
{
    Track track;
    if (endsWithChd(path)) {
#ifdef KONSOLOS_HAVE_CHDR
        track.chd = openChd(path, wanted);
        return track.chd ? new Track(track) : nullptr;
#else
        return nullptr;
#endif
    }
    track.file = g_files.open_track(path, wanted);
    return track.file ? new Track(track) : nullptr;
}

size_t readSector(void *handle, uint32_t sector, void *buffer, size_t bytes)
{
    auto *track = static_cast<Track *>(handle);
#ifdef KONSOLOS_HAVE_CHDR
    if (track->chd)
        return readChd(*track->chd, sector, static_cast<uint8_t *>(buffer), bytes);
#endif
    return g_files.read_sector(track->file, sector, buffer, bytes);
}

void closeTrack(void *handle)
{
    auto *track = static_cast<Track *>(handle);
#ifdef KONSOLOS_HAVE_CHDR
    delete track->chd;
#endif
    if (track->file)
        g_files.close_track(track->file);
    delete track;
}

uint32_t firstSector(void *handle)
{
    auto *track = static_cast<Track *>(handle);
#ifdef KONSOLOS_HAVE_CHDR
    if (track->chd)
        return track->chd->firstSector;
#endif
    return g_files.first_track_sector(track->file);
}

} // namespace

uint32_t achievementConsole(const std::string &systemId)
{
    static const std::pair<const char *, uint32_t> consoles[] = {
        {"nes", RC_CONSOLE_NINTENDO}, {"snes", RC_CONSOLE_SUPER_NINTENDO}, {"gb", RC_CONSOLE_GAMEBOY},
        {"gbc", RC_CONSOLE_GAMEBOY_COLOR}, {"gba", RC_CONSOLE_GAMEBOY_ADVANCE}, {"md", RC_CONSOLE_MEGA_DRIVE},
        {"psx", RC_CONSOLE_PLAYSTATION}, {"n64", RC_CONSOLE_NINTENDO_64}, {"dreamcast", RC_CONSOLE_DREAMCAST},
        {"psp", RC_CONSOLE_PSP}, {"pce", RC_CONSOLE_PC_ENGINE}, {"sms", RC_CONSOLE_MASTER_SYSTEM},
        {"gg", RC_CONSOLE_GAME_GEAR}, {"ngp", RC_CONSOLE_NEOGEO_POCKET}, {"wswan", RC_CONSOLE_WONDERSWAN},
        {"vb", RC_CONSOLE_VIRTUAL_BOY}, {"lynx", RC_CONSOLE_ATARI_LYNX}, {"a2600", RC_CONSOLE_ATARI_2600},
        {"a7800", RC_CONSOLE_ATARI_7800}, {"arcade", RC_CONSOLE_ARCADE}, {"pokemini", RC_CONSOLE_POKEMON_MINI},
        {"3do", RC_CONSOLE_3DO},
    };
    for (const auto &[id, console] : consoles) {
        if (systemId == id)
            return console;
    }
    return 0;
}

std::string achievementHash(uint32_t console, const std::string &path)
{
    static std::once_flag once;
    std::call_once(once, [] {
        rc_hash_get_default_cdreader(&g_files);
        rc_hash_cdreader reader{&openTrack, &readSector, &closeTrack, &firstSector};
        rc_hash_init_custom_cdreader(&reader);
    });
    char hash[33] = {};
    if (console == 0 || path.empty() || !rc_hash_generate_from_file(hash, console, path.c_str()))
        return {};
    return hash;
}

} // namespace konsolos
