# Konsolos.Terminal

The PocketTerm35's terminal module. It offers a terminal built on libvterm and a PTY to
QML under the name `Konsolos.Terminal`, and consists of the static library
`konsolosterm` and a QML plugin. konsolos-shell loads the module through AppHost; it is
not a separate Wayland application. It needs `libvterm-dev` (Debian) or `libvterm`
(Homebrew).

## Files

| File | What it does |
| --- | --- |
| `src/ptyprocess.*` | `forkpty`, `TERM=xterm-256color`, `COLORTERM=truecolor`, signal reset in the child |
| `src/vtscreen.*` | libvterm wrapper without Qt: 5000 lines of scrollback, alternate screen, 256 colours and truecolor, wide characters, OSC title, OSC callback |
| `src/keymap.*` | Maps Qt keys to libvterm keys |
| `src/terminalsession.*` | One tab: `QSocketNotifier`, working directory from OSC 7, exit code and duration from OSC 133, last command and its output, cached git branch, mode name, one-shot Ctrl/Alt, bash integration through `PROMPT_COMMAND`/`PS0` if they are not set, per-tab appearance, reconnecting a dropped SSH session |
| `src/sshsessioninfo.*` | The strip above SSH tabs: address, key, latency, forwarding, tmux and duration |
| `src/terminaltabs.*` | Tab model |
| `src/terminalview.*` | `QQuickPaintedItem` renderer: box drawing, cursor styles, scrolling with Shift+PgUp/PgDn and by dragging, selecting to the clipboard with a long press and drag, pasting with Ctrl+Shift+V |
| `src/boxdraw.*` | Box drawing characters |
| `src/terminalthemes.*` | Themes: Night, Amber, Phosphor, Raspberry, Light Raspberry, Paper |
| `src/terminalsettings.*` | Singleton; the `[terminal]` group in `~/.config/konsolos/konsolos.conf`: `fontFamily`, `fontSize` (11–17), `theme`, `cursorStyle` (`block`\|`bar`), `keybarMode` (`auto`\|`show`\|`hide`). The `KONSOLOS_CONFIG` environment variable overrides the file path |
| `src/sshconfig.*` | `ssh_config` parser, used only by its own test; `Konsolos.Ssh` has a separate parser (`ssh/src/sshconfigfile.*`) |
| `qml/TerminalApp.qml` | Root of the app |
| `qml/TerminalTabBar.qml` | Tab bar |
| `qml/TerminalStatusLine.qml` | Status line |
| `qml/TerminalKeyBar.qml` | Key bar |
| `qml/AppearancePanel.qml` | Appearance panel |
| other files in `qml/` | Small helper components |
| `dev/` | The `konsolos-term-dev` runner; not installed |
| `tests/` | Tests |

## Interface to the shell

What `TerminalApp` exposes:

- `tabs`: the tab model.
- `initialCommand`: command to run at startup.
- `showSectionKeys`: whether to show the L/R hints.
- `showOwnHints`: the module's own hint line.
- `reopenOnLastClose`: opens a new tab when the last one closes.
- `menuOpen`: whether the appearance panel is open.
- `hints`: list of hints, each `{ key, label, trailing }`.
- `allTabsClosed()`: signal; the last tab closed and `reopenOnLastClose` is off.
- `newTab(command, sshHost)`: opens a new tab.
- `openMenu()`: START; opens or closes the appearance panel.
- `prevSection()` / `nextSection()`: L/R; moves between sections while the panel is open, otherwise between tabs.
- `back()`: closes the panel or the selection and returns `true`; otherwise `false`, because B is Esc in the terminal.
- `focusTerminal()`: gives focus to the terminal.

Keyboard:

- Ctrl+Shift+T: new tab
- Ctrl+Shift+W: close the tab
- Ctrl+Shift+K: Katip
- ScrollLock: game key mode (A Enter, B back, L/R tabs)
- Ctrl+PgUp / Ctrl+PgDn: switch tabs
- Shift+PgUp / Shift+PgDn: scroll
- Ctrl+Shift+V: paste

## Dropped SSH sessions

If `ssh` exits with code 255 and the session had been open for at least 5 seconds, it is retried five times in the same tab at growing intervals, and the earlier text stays on screen. Connections that end at once, such as after a wrong password, are not retried. While you are in another tab, the warning appears at the top.

## Layout

- The tab bar is 32 px, the status line 22 px and the key bar 42 px high.
- At 640×456 with 13 px text (16 px line height) there are 80×21 cells while the key bar is shown.
- Without the key bar there are 80×24 cells, which is what btop's default layout needs.

## Left out on purpose

There are no game button shortcuts while typing (holding Y for Ctrl, R + D-pad for scrolling): on this device A/B/X/Y/L/R send the same key codes as the letters. ScrollLock switches to a separate mode instead.

## Development

```
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build
```

Tests: `vtscreen_test`, `sshconfig_test`, `term_session_test`, `view_test`,
`settings_test`, `term_ui_test`.

Environment variables:

- `KONSOLOS_TERM_NO_INTEGRATION=1`: turns off the bash integration.
- `KONSOLOS_TERM_FONT_DIR`: loads fonts in tests.
- `KONSOLOS_SHOT_DIR`: where `term_ui_test` puts its screenshots.

Runner: `build/term/konsolos-term-dev [--status] [command…]`

- `KONSOLOS_SHOT=file.png`: writes a screenshot.
- `KONSOLOS_SHOT_DELAY`: how long to wait before it.
- `KONSOLOS_SHOT_MENU=1`: takes it with the appearance panel open.
- F1 or Pause opens the appearance panel; Alt+←/→ stand for L/R in the runner.
