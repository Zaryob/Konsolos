# Konsolos user guide

*[Türkçe](tr/user-guide.md)*

Konsolos is everything you see when you switch on the PocketTerm35: the login screen, the home screen, the terminal, files, network settings and games. This guide is for someone holding the device for the first time; you do not need to know Linux.

- [The first five minutes](#the-first-five-minutes)
- [Keys](#keys)
- [Connecting to Wi-Fi](#connecting-to-wi-fi)
- [Pairing a Bluetooth device](#pairing-a-bluetooth-device)
- [Working with files](#working-with-files)
- [Terminal](#terminal)
- [Katip: help in the terminal](#katip-help-in-the-terminal)
- [Connecting to another computer (SSH)](#connecting-to-another-computer-ssh)
- [Device status and shutting down](#device-status-and-shutting-down)
- [Notifications](#notifications)
- [Music and video](#music-and-video)
- [Pins](#pins)
- [Community apps](#community-apps)
- [Playing games](#playing-games)
- [When something goes wrong](#when-something-goes-wrong)
- [Limits](#limits)

To install Konsolos on a device, see [installation.md](installation.md); for game emulators, see [emulators.md](emulators.md).

## The first five minutes

1. Switch the device on. The login screen follows the boot screen.

   ![Login screen](img/login.png)

2. Type your password and press **Enter**. **F2** shows what you are typing, **F3** changes the keyboard layout.
3. The home screen opens. Pick a tile with the arrow keys and open it with **A** or **Enter**. Pressing the number in the tile's corner (**1**–**6**) opens it too.
4. To go back, hold **SELECT**. It takes you to the home screen from anywhere.

![Home screen](img/home.png)

**Choosing what stands on the home screen.** There is room for six apps. **Apps** (**X**) lists all of them. Press **Y** on a tile to put another app there or to move the tile. The other way round, press **Y** on an app in **Apps** and pick its place.

The bar at the very bottom always shows which key does what where you are. When you are stuck, look there first.

## Keys

Three keys are enough:

| Key | What it does |
|---|---|
| **SELECT** | Once: the panel with the last five apps you opened. Twice: the previous app. Hold: the home screen. |
| **START** | The menu of the app you are in. On the home screen, [quick settings](#quick-settings). |
| **Arrow keys** | Move the selection. |

![Switch panel](img/switcher.png)

In the panel, ◀ ▶ choose an app and **A** opens it. The keys **1**–**5** open the app with that number. **L** and **R** change the volume.

The panel and the menu open when you let go of the key. While you hold **SELECT** or **START**, another key does something of its own:

| Keys | What they do |
|---|---|
| Hold **SELECT**, press **START** | The home screen |
| Hold **SELECT**, press **B** | Esc |
| Hold **START**, press **Y** | [Settings](#settings) |

The other game buttons:

| Key | What it does |
|---|---|
| **A** | Open, confirm (same as Enter) |
| **B** | Back. On the first page of an app it goes to the home screen. |
| **X**, **Y** | Depends on the app; shown in the bottom bar |
| **L**, **R** | Previous and next section |

> **I pressed A and it typed "a".** The device's A, B, X, Y, L and R buttons send exactly the same signal as those letters on the keyboard. In a text box or in the terminal they are therefore typed as letters. In a text box, use **Enter** to confirm and **Esc** to cancel.

Shortcuts for keyboard lovers:

| Shortcut | What it does |
|---|---|
| Ctrl+Shift+Space | Switch panel |
| Ctrl+Shift+0 … 6 | Straight to the home screen, Terminal, SSH, Files, System, Network, Retro console |
| Ctrl+Shift+K | Katip, in the terminal and on the System, Network and SSH screens |
| Alt+Tab | The previous app |
| Ctrl+Alt+Q | Close the external window in front |
| Lock key (on the Fn layer) | Lock the screen |

The Fn layer of the keyboard also has these keys. They work in every app and on the lock screen:

| Shortcut | What it does |
|---|---|
| Fn+T, Fn+Y, Fn+U | Previous track, pause or play, next track |
| Fn+W, Fn+E, Fn+R | Mute, quieter, louder |
| Fn+-, Fn+= | Darker, brighter |
| Fn+C | Turn the screen off or on |

A note at the bottom of the screen shows the new volume or brightness for a moment. Fn+W, Fn+E and Fn+R change the volume of Konsolos only with the [keyboard addition](installation.md#keyboard-addition); without it they act on the built-in speaker alone, and no note appears for them.

## Connecting to Wi-Fi

![Network screen](img/network.png)

1. Press **5** (Network) on the home screen.
2. Select your network and press **A**.
3. If asked, type the password and press **Enter**.

The list says **connecting…** under the network until the connection is there, then **connected** next to it.

Your IP address and connection details appear on the right. **Y** refreshes the list. To delete a saved network, press **X** on it and choose **Forget**. If you are connected to it, the connection is cut.

A network that does not show its name is not in the list. Add it with **START → Add hidden network**.

**To set the address by hand**, press **A** on the network you are connected to, or choose **START → Connection settings**. On the first row ▶ switches from **Automatic** to **Manual**. Fill in the address, the gateway and the DNS servers, go to **Apply** and press **A**. **B** leaves without changing anything.

The **Tools** section (reach it with R) has ping, DNS lookup and open ports. The quickest answer to "is it the internet or just that site?" is to ping 1.1.1.1 there.

## Pairing a Bluetooth device

![Bluetooth screen](img/bluetooth.png)

1. Put your headphones or keyboard into pairing mode.
2. In the **Network** app, press **R** until you reach **Bluetooth**.
3. Start scanning with **Y**. When your device appears, select it and press **A**.
4. If a code appears, check that it matches the one on the device and choose **Pair**. For keyboards you are asked to type the code on the keyboard itself and press Enter.

**A** also connects and disconnects a paired device; press **X** twice to forget it. A paired device connects by itself the next time you turn it on.

### Headphones

When headphones connect, the sound moves to them. The right side of the Bluetooth screen shows their codec, their delay and, if they report it, their battery. **▶** goes to the **Sound output** list there, where you can switch between the headphones and the speaker.

If the headphones disconnect while music is playing, the music pauses, so it does not start playing out loud. **A** in the warning continues on the speaker.

Bluetooth sound arrives late, which you notice in games. When you start a game with headphones on, a window shows the delay: **A** plays with the headphones, **X** uses the speaker until you leave the game.

If Bluetooth does not work at all, the screen says why, and **A** tries to fix it: **Unblock** when it is blocked by software, **Start the service** when its service is not running.

## Working with files

![Files](img/files.png)

Places and drives are on the left, files in the middle, a preview of the selected file on the right.

| What you want | Key |
|---|---|
| Enter a folder / go up one | **A** or **▶** / **◀** |
| Move to the left column and back | **L** and **R** |
| Mark several files | **X** on each |
| Copy, move, rename, compress, delete | **START** |
| Open a terminal in this folder | **Y** |
| Show or hide hidden files | **.** (full stop), or **START → Show hidden** |

To copy a file somewhere else: **START → Copy** on the file, go to the target folder, **START → Paste**. A file with the same name is never overwritten; the new one gets "(2)" added to its name. A file you chose to move looks faded until you paste it. "Move to trash" does not delete a file for good, it moves it to the trash.

**A** on a picture opens it full screen; ◀ ▶ go to the previous and next picture in the folder and **B** closes it. The screenshots you take in games are on the left, under **Game pictures**.

A USB drive shows up on the left marked **new**; selecting it mounts and opens it. Before unplugging it, tap the ⏏ icon next to it.

### Files on another computer

Computers you added in the SSH app are also listed in the left column, under **Network**. Go to the column with **L**, select the computer and press **A**; its files open like a folder of your own. When you are done, press **X** on it to disconnect.

- You must have connected to that computer with SSH once and accepted its fingerprint, and you must use a **key** rather than a password; Files does not ask for passwords.
- Network folders have no trash. A deleted file does not come back, so Konsolos asks you separately.

The letters **M** and **?** next to a file name matter only if you use Git: a changed file, and one not added yet.

## Terminal

![Terminal](img/terminal.png)

| What you want | Key |
|---|---|
| New tab | Ctrl+Shift+T |
| Close the tab | Ctrl+Shift+W |
| Switch between tabs | Ctrl+PgUp / Ctrl+PgDn |
| Scroll up | Shift+PgUp |
| Paste | Ctrl+Shift+V |
| Font size and colour theme | **START** |
| Use the game buttons instead of letters | ScrollLock |

To copy text, press and hold your finger on the screen, then drag.

After ScrollLock, the A button acts as Enter and L and R switch tabs. "Game key mode" is shown in the corner; press ScrollLock again to go back to letters.

If a command ends with an error the tab does not close at once, so you can read the message. **Enter** closes it, **R** tries again.

## Katip: help in the terminal

![Katip](img/katip.png)

Katip ("clerk") is a small language model that suggests commands when you are stuck in the terminal. It runs on the device; your questions are not sent to the internet.

**Ctrl+Shift+K** opens the panel while you are in the terminal.

- **Enter** without typing anything: explains the error of the last command.
- Type a question and press **Enter**, for example "find files over 100 MB in this folder".
- **A** puts the suggestion on the command line, **Y** copies it, **B** closes the panel. **Tab** asks for another suggestion, **↑↓** go through earlier questions.

Katip never runs a command itself. It writes it on the line and you press Enter. Suggestions that delete files or change the system carry a warning. It is a small model and can be wrong, so read a command before you run it.

You have to install it once. This downloads the model (1.1 GB) and builds the program that runs it on the device. It takes about half an hour, so keep the device plugged in:

```bash
konsolos-assistant install
```

An answer takes 10–20 seconds on this device. After 5 minutes without a question the model is unloaded to free memory, and your next question loads it again. Katip does not run while a game or video is on, when the battery is low or when the processor is very hot; the panel's title shows the reason.

### Katip on the System, Network and SSH screens

![Katip on the SSH screen](img/katip-ssh.png)

**START → Ask Katip** or **Ctrl+Shift+K** opens the same panel on these screens. It first looks at the device and says what it found, which takes a few seconds:

- On the System screen it checks the processor, memory, disk, temperature, power and failed services. In the **Services** section it looks at the selected service and its log.
- On the Network screen it checks the Wi-Fi connection, the router, the internet and DNS.
- On the SSH screen it tries to connect to the selected server and says why it fails.

Under the finding there is a command that helps. **A** opens a new terminal tab and types it there; you press Enter. **Tab** shows the next command and **B** closes the panel.

To ask something, press **X**, type the question and press **Enter**.

## Connecting to another computer (SSH)

![SSH](img/ssh.png)

A green dot means the computer is up, a grey one means it cannot be reached.

**To add a computer:** **START → New server**. Fill in the name, user and address, move between the fields with **Tab** and save with **START**.

**To connect:** select it and press **A**. It opens in the terminal. The strip at the top shows the address, the latency and how long the connection has been open.

**If the connection drops** (Wi-Fi went away, the device slept) the tab does not close. Konsolos tries to reconnect in the same tab, and the earlier text stays. If you also want the work on the other side to keep running, use `tmux` there.

On the first connection you are shown a **fingerprint**. It identifies the computer on the other side. For a device on your own network it is usually safe to accept; if you are not sure, ask the computer's owner.

![The fingerprint question](img/ssh-fingerprint.png)

If you see **"Server identity has changed"** for a computer you have connected to before, stop. The computer may have been reinstalled, but someone may also be trying to get in between. Konsolos does not connect in this case; the screen tells you what to do.

> If you edit `~/.ssh/config` by hand: Konsolos keeps its own entries in a separate file (`~/.ssh/config.d/konsolos.conf`). It adds a single `Include config.d/*` line to the top of your file once and touches nothing else.

## Device status and shutting down

![System](img/system.png)

The **System** app has four sections; **L** and **R** move between them.

- **General:** processor, temperature, memory, disk. If it says "no throttling" next to the temperature, all is well.
- **Processes:** what is slowing the device down? The busiest one is at the top. Select a stuck program and choose **A → Stop**.
- **Services:** things running in the background.
- **Power:** update, turn off the screen, lock, restart, shut down.

The quickest way to shut down: **START → Shut down** on the home screen.

### Quick settings

![Quick settings](img/quick-settings.png)

**START** on the home screen opens quick settings. Move with the arrow keys and press **A**.

- **Wi-Fi** and **Bluetooth** turn on and off, and show what you are connected to.
- **Katip** and **Console** open those screens.
- While something plays, its name is here with the pause button.
- On the **Volume** row, ◀ ▶ change the volume.
- On the **Brightness** row, ◀ ▶ change the brightness. The row is there only with the [keyboard addition](installation.md#keyboard-addition). The brightness stays the same after you log in again.
- The bottom row locks the device, turns off the screen, logs out, restarts and shuts down.
- **Y** or the button at the top opens [Settings](#settings).

The volume is also in the switch panel (**SELECT**, then **L** and **R**) and in the pause menu of a game.

**To lock** the device, choose **Lock** in quick settings or press the lock key on the Fn layer. Your password unlocks it; while it is locked, no key reaches the app behind. The lock screen shows what is playing. While the password box is empty, **▼** pauses and ◀ ▶ change the track.

![Lock screen](img/lock.png)

**Turn off screen** and Fn+C turn off the picture and, with the [keyboard addition](installation.md#keyboard-addition), the light behind it. Any key turns the screen back on, and that key does nothing else.

**Logging out** stops the music.

**Battery:** this device does not report its battery level to software, so Konsolos shows no number. Watch the lights on the board for the charging status.

### Settings

Open **Settings** from quick settings with **Y**, or from the list under **X** on the home screen. **L** and **R** move between the sections.

**Appearance.** Pick one of the six themes with the arrow keys and press **A**. Every screen changes at once, the terminal and the retro console included. Paper and Light Raspberry are the light ones.

![Appearance](img/appearance.png)

**Screen.** ▲ ▼ choose a row, ◀ ▶ change its value:

- **Brightness**, with the keyboard addition.
- **Screen saver:** Clock, Stars, Code rain or off. **Start the screen saver** is the time without a touch before it appears; at first it is 5 minutes.
- **Turn the screen off:** the time without a touch before the screen goes dark. At first it is never.
- **Ask for the password afterwards:** locks the device when the screen saver starts or the screen goes off.
- **Show the screen saver now** shows the one you chose.

While music, radio or a podcast plays, the screen saver does not start and the screen does not go off. The time starts again when you pause. On a locked device it runs during music too.

![Settings, screen section](img/settings-screen.png)

**Sound.** The volume, mute, and the device the sound comes out of.

## Notifications

![A notification](img/notification.png)

Short messages, such as an app that crashed or a word from a community app, appear as a strip at the top of the screen and go away by themselves; a tap closes them at once. If several arrive together, they are shown one after another.

An app that crashed is marked **crashed** on the home screen. What a community app wrote before it closed is in `~/.local/state/konsolos/apps/<id>.log`.

While you play a game, notifications wait and are shown when you leave it. Only important warnings, such as a hot processor, appear on top of the game.

## Music and video

![Music](img/music.png)

Press **X** on the home screen and open **Music**. It plays the music in your `~/Music` folder and the videos in `~/Videos`.

**Music.** The **Library** section (reach it with L/R) lists your albums. Files without an album name are below them, under **Songs without an album**. **A** plays, **X** adds to the queue. On the player screen:

| Key | What it does |
|---|---|
| **A** | Play / pause |
| **◀ ▶** | Previous / next track |
| **▲ ▼** | Volume |
| **Y** | Choose the headphones or the speaker; the track goes on |

![Library](img/music-library.png)

The music keeps playing when you switch to another app. ▲ ▼ change the same volume as in quick settings.

**Radio.** The **Radio** section lists internet radio stations; **A** plays the selected one. The player shows the name of the station and, if the station sends it, the song.

![Radio](img/music-radio.png)

**Podcasts.** The **Podcasts** section lists the podcasts you follow. **A** opens one, and **A** on an episode plays it.

![Podcasts](img/music-podcast.png)

**Video.** Select a file in the **Video** section and press **A**.

![Video](img/music-video.png)

| Key | What it does |
|---|---|
| **A** | Play / pause |
| **◀ ▶** | 10 seconds back / forward |
| **L** / **R** | Previous / next chapter, if the video has chapters |
| **X** | Change the subtitles |
| **▲ ▼** | Volume |
| **B** | Back to the list |

## Pins

![Pins](img/pins.png)

Press **X** on the home screen and open **Pins**. This is a live view of the GPIO header inside the device: which pins are inputs, which are outputs, and whether each one is 0 or 1 right now.

- Select a pin with the arrow keys. **A** starts watching it, and the line on the right shows its changes.
- **Y** changes the pin's direction (input / output). Before a pin becomes an output, a question asks you to check what is connected. On an output pin, **A** flips its value.
- **X** chooses the internal resistor (pull-up, pull-down, none).
- Locked pins are used by the device itself and cannot be changed.

When you leave the panel, pins you made outputs go back to being inputs.

In the **Bus and PWM** section, **Y** scans for connected I2C devices and shows their addresses. Addresses marked **UU** are in use by the device's own drivers.

![I2C scan](img/pins-i2c.png)

## Store

The **Store** (in **Apps**, **X** on the home screen) installs Debian's apps and packages. It has three sections; **L** and **R** move between them.

![Store](img/store.png)

- **Discover:** categories on the left, apps on the right. The first category, **Fits this screen**, has terminal programs that work well at 640x480.
- **Installed:** the apps that are on the device.
- **Updates:** the packages that have a new version. **A** installs all of them after asking, **Y** looks for updates again. System → Power → Update opens the same list.

Press **X** in Discover to search. The search looks through every package of Debian, not only the apps.

Select an app to read about it and see how much it downloads, then press **A** on **Install**. It asks first: move to **Install** with the right arrow and press **A** again. If the device asks for a password, type the one you log in with. You can leave the screen while it installs. When it is done, **Open** starts the app, and the app is in **Apps** as well.

To remove an app, press **START → Remove** on it in **Apps**, or open its page in the Store. A package that other packages or Konsolos itself need cannot be removed; the page says which ones need it.

If the list is empty, press **Y** to download the catalogue.

## Community apps

![Apps](img/apps.png)

**Apps** (**X** on the home screen) is also where you install small apps written by other people. An app comes as a single file ending in `.kpk`.

1. Put the package into your `~/Downloads` folder.
2. Press **X** in **Apps** to list the downloaded packages.
3. Select the package. Before installing, you see what the app wants to use: the network, notifications, files. You also see whether it is signed by someone you trust; **unsigned · developer** means that nobody vouches for it.

   ![Permission screen](img/app-permissions.png)

4. If you accept, the app is installed and appears in **Apps**. **A** opens it, **Y** puts it on the home screen, and **START → Remove** deletes it.

Community apps run in windows of their own, separate from the shell. If one crashes, only that app closes.

To write your own: [Writing apps](app-development.md).

## Playing games

You need to install the emulators once: press **6** on the home screen (Retro console), then **A**, and choose **Install all the basic systems**. It downloads what NES, SNES, Game Boy, Game Boy Advance, Mega Drive and PlayStation need. For the other systems and for copying games, see [emulators.md](emulators.md).

![The list of emulators](img/emulators.png)

![Game list](img/retro-games.png)

Then, on the home screen: **6** (Retro console) → system → game → **A**. Systems you have games for come first and are in colour; the others are grey.

Pressing **SELECT and START together** during a game pauses it and opens a menu:

![In-game menu](img/retro-menu.png)

- **Save state / Load state:** keeps that exact moment. There are three slots, chosen with ◀ ▶.
- **Volume:** change it with ◀ ▶.
- **Fast forward:** for skipping long conversations.
- **Disk:** appears for PlayStation games with several discs; choose a disc with ◀ ▶ and press **A**.
- **Game settings → Motion:** *Smooth* evens out scrolling, *Sharp* shows every frame as it is.
- **Game settings → Scale:** how the picture fills the screen.
- **Game settings → Buttons:** the buttons of the game and the key for each. To change one, press **A** on it and then the new key.
- **Save and exit:** leaves the game where it is and returns to the list.

A short press of SELECT goes to the game. To leave the console for the home screen, **hold** SELECT.

## When something goes wrong

**The screen went dark.** Press a key; "Turn off screen" may have been chosen. If that does not help, one of the Fn combinations on the keyboard switches the screen off in hardware; press the same keys again.

**The keyboard stopped after I pressed a button on the back.** The right one of the two buttons (RESET) restarts the keyboard. After two presses in a row the keys stop working; Konsolos brings them back within 15 seconds.

**An app is stuck.** Hold SELECT to return to the home screen. You can stop it in System → Processes.

**I mistyped the Wi-Fi password.** Select the same network and try again; a wrong password is not saved.

**I tried to start a service and it said "Authorization required".** The installer gives this right to users in the `sudo` group while they are at the device. If your user is not in that group, type `sudo systemctl restart SERVICE` in the terminal.

**The interface is in the wrong language.** It follows the device's system language. Choose a locale with `sudo dpkg-reconfigure locales` and restart the device. English and Turkish are included; every other language gets English.

**A system or game does not show up in the retro console.** See the list on the [games page](emulators.md#my-game-does-not-show-up).

**The login screen never appears.** Connect from another computer over SSH, or switch to a text console with Ctrl+Alt+F2, and run this in the Konsolos folder; the device returns to its old desktop:

```bash
sudo scripts/uninstall.sh
```

## Limits

- There is no **battery percentage**; the device does not report it to software.
- HDMI is the only **sound card** the device has.
- **Nintendo 64, Dreamcast and PSP** games start, but heavy scenes can drop frames. Their cores have to be built on the device ([details](emulators.md#nintendo-64-dreamcast-and-psp)).
- Windows shares (SMB) do not appear in Files; only computers reached over SSH can be connected.
