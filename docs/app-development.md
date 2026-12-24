# Writing apps

You can write small apps for Konsolos in QML. An app runs in its own process, in a window separate from the shell, and gets the shell's look and key layout from the `Konsolos.UI` components. The example on this page is the [`examples/hello`](../examples/hello) app in this repository.

![The example app](img/hello.png)

## Folder layout

```text
hello/
├── manifest.toml
├── icon.svg
└── qml/
    └── Main.qml
```

## manifest.toml

```toml
[app]
id = "io.github.username.hello"       # reverse domain name, unique
name = "Hello"                        # the name users see
version = "1.0.0"
entry = "qml/Main.qml"
icon = "icon.svg"
accent = "#79C0FF"                    # accent colour
framework = "1.0"

[permissions]
notifications = true                  # KApp.notify()
files = "own"                         # "own" or "documents"
# network = ["api.example.com"]       # http(s) to these hosts only
```

An app gets only what its manifest asks for:

| Permission | Effect |
|---|---|
| `network` | Requests go only to the listed domains and their subdomains. Without a list, every request is refused. |
| `notifications` | Without it `KApp.notify()` returns `false`. |
| `files = "own"` | `KApp` reads and writes only the app's own data folder. |
| `files = "documents"` | `KApp` also reaches the Documents folder through names starting with `documents/`. |

The user sees these permissions on screen before installing.

## Main.qml

```qml
import QtQuick
import Konsolos.UI

KApplication {
    id: app
    tabs: ["Counter", "About"]
    hints: [
        { "key": "A", "label": "Add one" },
        { "key": "L/R", "label": "Tab" }
    ]

    property int count: parseInt(KApp.readText("count.txt") || "0")

    initialPage: KPage {
        focus: true
        Keys.onPressed: (event) => {
            if (event.key === Qt.Key_A) {
                app.count++
                KApp.writeText("count.txt", String(app.count))
                event.accepted = true
            }
        }
        KCard { anchors.centerIn: parent; caption: "Counter"; value: String(app.count); current: true }
    }
}
```

`KApplication` draws the top bar, the tabs and the key hint bar at the bottom. **L/R** switch tabs; **B** goes back a page, or closes the app on the first one.

### Components

| Component | Purpose | Main properties |
|---|---|---|
| `KApplication` | Root of the app | `title`, `tabs`, `currentTab`, `hints`, `initialPage`, `push()`, `pop()`, `menuRequested` (START) |
| `KPage` | One page | `title` |
| `KTabs` | Tab strip | `model`, `current`, `selected(index)` |
| `KButton` | Button | `text`, `key` (the key shown next to it), `primary`, `clicked()` |
| `KCard` | Information card | `caption`, `value`, `detail`, `current` |
| `KChoice` | A choice changed with ◀ ▶ | `model`, `currentIndex`, `currentValue`, `activated(index)` |
| `KSlider` | Slider | `from`, `to`, `value`, `step`, `moved(value)` |
| `KDialog` | Confirmation dialog | `title`, `text`, `danger`, `open()`, `accepted()`, `rejected()` |

### KApp

| | |
|---|---|
| `KApp.id`, `KApp.name`, `KApp.accent` | Values from the manifest |
| `KApp.readText(name)` | Reads a file from the data folder; `""` if it does not exist |
| `KApp.writeText(name, text)` | Writes a file, creating folders as needed |
| `KApp.exists(name)`, `KApp.remove(name)` | Checks for a file, deletes it |
| `KApp.notify(text, kind)` | Shows a notification in the shell, prefixed with the app's name; the kind is `info`, `ok`, `warn` or `error` |
| `KApp.lastError` | Why the last failed operation failed |

File names are relative to the data folder (`notes.txt`, `lists/today.json`). Names cannot leave it with `..`.

## Packaging and installing

`kons` is the script at `system/bin/kons`; the installer puts it on the device. `kons help` lists its commands.

```bash
kons check examples/hello      # check the manifest and files
kons package examples/hello    # build io.github.zaryob.hello-1.0.0.kpk
```

Copy the package to `~/Downloads` on the device and install it with **Apps → X**. An installed app lives in `~/.local/share/konsolos/apps/<id>/` and its data in `~/.local/share/konsolos/app-data/<id>/`. Removing the app deletes both.

### Trying changes on the device

```bash
kons send pocket@192.168.1.50 examples/hello --watch
```

This copies the folder to the device over SSH and copies it again each time a file changes. If the app is open there, it reloads and shows the change after 1 to 2 seconds. Without `--watch` it copies once. The computer needs `rsync`.

What the app prints, including `console.log`, is in `~/.local/state/konsolos/apps/<id>.log` on the device.

### Signing a package

If `KONSOLOS_MINISIGN_KEY` holds the path of your [minisign](https://jedisct1.github.io/minisign/) secret key, `kons package` also writes `<package>.kpk.minisig`. Put both files into `~/Downloads`.

The device shows **signed · NAME** before installing if `minisign` is installed there and `~/.config/konsolos/trusted-keys/NAME.pub` is the matching public key. With an unknown key or a changed package it shows **unsigned · developer**; the app can still be installed.

### What a package may contain

A `.kpk` file is a zip archive. Its contents are listed and checked before anything is unpacked: absolute paths, `..`, symbolic links and oversized packages are rejected.
