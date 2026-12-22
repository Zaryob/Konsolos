# Translations

Konsolos has two sets of catalogues, both in the gettext `.po` format:

| Files | What they translate | Source language |
|---|---|---|
| `i18n/<lang>.po` | the interface (QML and C++) | Turkish |
| `i18n/cli/<lang>.po` | the shell scripts and the installer | English |

The language follows the system locale. English is used for every language that has no
catalogue.

## The interface

The source language of the interface is Turkish. Strings are written in Turkish in the
code and marked with `qsTr()` (QML), `tr()` or
`QCoreApplication::translate("Context", "…")` (C++). Translations are kept in gettext
`.po` files; Qt's `.ts` format is only an intermediate output and is never edited by hand.

## Adding a language

```sh
cp i18n/konsolos.pot i18n/de.po
cp i18n/cli/konsolos-cli.pot i18n/cli/de.po
```

Fill in the `Language: de` line in the headers, and `Plural-Forms` if the language needs
it. Translate the files with Poedit or another gettext tool, then rebuild. For the
interface it can help to have `i18n/en.po` open next to it, because the source text is
Turkish.

## Updating

When strings change in the code:

```sh
scripts/i18n-update.sh
```

The script regenerates `i18n/konsolos.pot` and `i18n/cli/konsolos-cli.pot` from the
source, merges them into every `.po` file and prints how many strings are translated in
each language. It needs `lupdate` and `lconvert` (package `qt6-l10n-tools`) and `gettext`.

## Trying it

```sh
KONSOLOS_LANG=de build/cmake/shell/konsolos-shell --window
KONSOLOS_LANG=de system/bin/konsolos-emulator help
```

Without `KONSOLOS_LANG` the system locale is used.

## Qt header lines

For Qt to read a `.po` file correctly, its header needs the lines
`"X-Qt-Contexts: true\n"` and `"X-Language: <lang>\n"`. Without the first, the value
`msgctxt "Context|"` is taken literally as the context and no translation matches;
without the second, plural forms collapse into one. The build
(`cmake/KonsolosPrepPo.cmake`) and `scripts/i18n-update.sh` add these lines if they are
missing. Do not change the `msgctxt` values; their form stays `Context|`.

## When writing code

QML and C++:

- Do not write your own wrapper such as `smTr("…")`: the extractor cannot see the string
  inside it, and the text always stays Turkish.
- Do not make decisions by looking at translated text (`text === "kapalı"`); use a
  separate flag.
- Write percentages as `qsTr("%%1").arg(n)`: Turkish shows %5, English shows 5%.
- Texts of `shell/data/apps.json` cannot be extracted; add them to
  `shell/src/apps_strings.cpp` as well.

Shell scripts:

- Write messages as `t "Installed: %s" "$name"`: a literal English format first, then the
  values. `t` adds no newline, and a literal per cent sign is written `%%`.
- Keep the order of the `%s` placeholders in translations; bash's `printf` cannot reorder
  them.

## Notes

- Keep placeholders such as `%1` and `%2` as they are.
- `msgctxt` names the QML file or C++ class a string comes from; do not change it.
- During the build the `.po` files are turned into `.qm` and embedded in the programs.
