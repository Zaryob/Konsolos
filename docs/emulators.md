# Games and emulators

*[Türkçe](tr/emulators.md)*

Konsolos plays old console games with small programs called **cores**, each imitating one console. You install the ones you want from the screen. Three steps and you are playing:

1. [Install the cores](#1-install-the-cores)
2. [Copy your games](#2-copy-your-games)
3. Press **6** on the home screen and pick a game

Konsolos does not download games or BIOS files. You have to provide those yourself from cartridges and discs you own.

## 1. Install the cores

Press **6** on the home screen (Retro console), then **X** for the list of emulators. If none is installed yet, **A** opens the list too.

![The list of emulators](img/emulators.png)

- **Install all the basic systems**, the first row, is enough for most people: NES, SNES, Game Boy, Game Boy Color, Game Boy Advance, Mega Drive and PlayStation. The whole download is under 5 MB.
- To install one system, select it and press **A**. **X** stops a download.
- **A** on an installed emulator removes it, after asking. Your games and saves are kept.

No administrator password is needed; everything is installed for your user only. You need an internet connection.

## 2. Copy your games

Every system has its own folder inside `Games` in your home folder. Installing an emulator creates its folder.

**From another computer** (a macOS, Linux or Windows terminal):

```bash
scp "My Game.nes" USER@DEVICE-ADDRESS:Games/nes/
```

**With a USB drive:** plug it in, copy the game in Files and paste it into the right folder, such as `Games/nes`.

If your home folder already has an `Oyunlar` folder from an earlier version, Konsolos keeps using that one.

| Folder | System | Size | BIOS |
|---|---|---|---|
| `nes` | NES | 0.7 MB | |
| `snes` | SNES | 1 MB | |
| `gb`, `gbc` | Game Boy, Game Boy Color | 0.5 MB (shared) | |
| `gba` | Game Boy Advance | 0.5 MB | |
| `md`, `sms`, `gg` | Mega Drive, Master System, Game Gear | 1.2 MB (shared) | |
| `psx` | PlayStation | 0.6 MB | optional |
| `pce` | PC Engine | 0.6 MB | |
| `ngp` | Neo Geo Pocket | 0.1 MB | |
| `wswan` | WonderSwan | 0.1 MB | |
| `vb` | Virtual Boy | 0.1 MB | |
| `lynx` | Atari Lynx | 0.1 MB | may be needed |
| `a2600`, `a7800` | Atari 2600, Atari 7800 | 0.5 MB, 0.1 MB | |
| `arcade` | Arcade | 22 MB | depends on the game |
| `pokemini` | Pokémon Mini | 0.1 MB | |
| `3do` | 3DO | 1.4 MB | optional |
| `n64`, `dreamcast`, `psp` | Nintendo 64, Dreamcast, PSP | built on the device ([details](#nintendo-64-dreamcast-and-psp)) | optional for Dreamcast |

**PlayStation tip:** if a game consists of `.cue` and `.bin` files, copy both; only the `.cue` shows up in the list. The single-file `.chd` format is more convenient.

**Games on several discs:** put the discs in the same folder and add an `.m3u` file with one disc name per line. The list shows a single game; to change discs, use the **Disk** row in the in-game menu.

```text
My Game (Disc 1).chd
My Game (Disc 2).chd
```

**Arcade tip:** copy the `.zip` files without unpacking them. A game does not start if its files do not match the version the core expects; in that case try the other core (`mame2003_plus`).

### Nintendo 64, Dreamcast and PSP

These three systems draw with the graphics chip. The ready-made downloads do not match the Raspberry Pi 5's graphics, so they are built from source on the device. Select them in the same list; a question comes first, because it takes long.

- Keep the device plugged in and the Retro console open until the build ends.
- The basic set does not include these three.
- On PSP the arrow keys are both the analogue stick and the D-pad. On Nintendo 64 and Dreamcast they are the stick; if a game wants the D-pad, change it in the in-game menu under **Game settings → Buttons → D-pad**. The same screen shows which key is which button.
- One game has been started on this device for each of the three. Heavy scenes can drop frames, on Dreamcast in particular.

### Adding cover art

Put an image with the same name as the game into the `covers` folder:

```text
Games/nes/My Game.nes
Games/nes/covers/My Game.png
```

## BIOS files

Some consoles need their own startup software. To see which file is missing, open the terminal and type:

```bash
konsolos-emulator bios
```

Put the files, with their names unchanged, into `~/.local/share/konsolos/retro/system/`. Files listed as "optional" are not needed to play.

## My game does not show up

Check in this order:

1. **Is the core installed?** Look in **Emulators** (**X** in the Retro console).
2. **Is the game in the right folder?** An NES game goes directly into `Games/nes`, not a subfolder.
3. **Is the extension right?** Such as `.nes`, `.sfc` or `.gba`. Unpack `.rar` and `.7z` files first.
4. Close and reopen the retro console; the list is read at startup.

If a game does not start and mentions "BIOS", see the BIOS section above.

## From the terminal

Everything on the Emulators screen can also be done in the terminal, and a little more. `konsolos-emulator` on its own opens a menu:

![The emulator menu](img/emulator-menu.png)

Or type commands:

```bash
konsolos-emulator list               # what exists and what is installed
konsolos-emulator install nes gba    # install by system name
konsolos-emulator install nestopia   # install a particular core
konsolos-emulator update             # update installed cores
konsolos-emulator remove gba         # remove (does not touch your games)
konsolos-emulator status             # summary: cores, missing BIOS files, number of games
```

`--dry-run` prints what would be done without changing anything. `--yes` answers yes to every question. `--from-source` builds on the device instead of downloading the ready-made file; it is slow and most people do not need it.

### Two cores for the same system

If a game is slow or misbehaves, try another core: **Change core** in the terminal menu. `snes9x2010` for SNES and `gpsp` for Game Boy Advance are lighter.

## Where are my saves?

Everything is under `~/.local/share/konsolos/retro/`. Copying that folder is a complete backup.

| Folder | Contents |
|---|---|
| `saves` | The games' own saves (cartridge battery) |
| `states` | Snapshots taken from the menu |
| `screenshots` | Screenshots |
| `system` | BIOS files |
| `cores` | Cores |

Removing a core, or Konsolos itself, does not delete your saves or games.

## Good to know

- **3DO:** the filmed clips in Road Rash are purple and orange. They are stored that way on the disc; the menus and the logo have their normal colours.
- **Smoothness:** the screen shows 75 frames per second, while most games produce 60. *Smooth* blends neighbouring frames to even out scrolling; if the picture looks blurry to you, choose *Sharp*.
- **Where do the files come from?** From the libretro project's official server (buildbot.libretro.com), over an encrypted connection. The server publishes no signatures; `konsolos-emulator` checks that a file is meant for this device and can be loaded, but cannot prove its origin beyond that. If that matters to you, use `--from-source`.
- **Licences:** cores listed as "non-commercial" may not be used in commercial products. That does not stop you from playing at home.
