# Contributing to Konsolos

Thanks for your interest. Konsolos is a small project built around one device, so a few rules keep it easy to work on.

## Language

- **Code is in English**: class, function, variable, QML component and property names, D-Bus names, file names and comments.
- **English is the first language users see.** Every user-visible string needs an English text; a language without a catalogue falls back to English.
- In QML and C++ the strings are written in Turkish inside `qsTr()` / `tr()` and translated in `i18n/en.po`. In shell scripts they are written in English inside `t "…"` and translated in `i18n/cli/tr.po`. Run `scripts/i18n-update.sh` after changing strings and fill in both files; if you do not know Turkish, leave that part to us.
- **Documentation is in English.** The user-facing pages also have a Turkish version in `docs/tr/`.
- Commit messages may be in Turkish or English.

## Building and testing

See [docs/development.md](docs/development.md). In short:

```sh
cmake -S . -B build/cmake -G Ninja
cmake --build build/cmake
ctest --test-dir build/cmake
```

Every module has its own tests; please add one for new behaviour. Screens can be checked on a desktop with `--window` and Xvfb (`scripts/test/shell-test.sh`).

## Design

- The device has a 640×480 screen and game buttons that send the same key codes as the letters A/B/X/Y/L/R. Every screen must be fully usable with the D-pad, A, B, L/R, START and SELECT, and should show its keys in the hint bar.
- A/B/L/R act as shortcuts only when no text field has focus.
- Use the shared look from `Konsolos.Common` (`Theme`, `KIcon`, hint bar) rather than new colours or fonts.

## Documentation

Only write down what has been tried on a real device or seen on screen. Keep the user guide (`docs/user-guide.md`) free of internals.

## What not to add

No ROMs, BIOS files, disc images, commercial game screenshots, logos or other copyrighted material, and no third-party files without a compatible licence. Test games, music and videos used in screenshots are generated for this project.

## Licence

By contributing you agree that your work is released under the [GPL-3.0](LICENSE).
