# ☆ Light Salt (kaiHEN 1.0.0+)

[![platform](https://img.shields.io/badge/platform-Switch%202-898c8c?logo=C.svg)](https://gbatemp.net/forums/nintendo-switch.283/?prefix_id=44)
[![language](https://img.shields.io/badge/language-C-ba1632?logo=C.svg)](https://github.com/topics/c)
[![GPLv2 License](https://img.shields.io/badge/license-GPLv2-189c11.svg)](https://www.gnu.org/licenses/old-licenses/gpl-2.0.en.html)
[![Latest Version](https://img.shields.io/github/v/release/ppkantorski/light-salt?label=latest&color=blue)](https://github.com/ppkantorski/light-salt/releases/latest)
[![GitHub Downloads](https://img.shields.io/github/downloads/ppkantorski/light-salt/total?color=6f42c1)](https://github.com/ppkantorski/light-salt/releases)
[![GitHub issues](https://img.shields.io/github/issues/ppkantorski/light-salt?color=222222)](https://github.com/ppkantorski/light-salt/issues)
[![GitHub stars](https://img.shields.io/github/stars/ppkantorski/light-salt)](https://github.com/ppkantorski/light-salt/stargazers)

**Light Salt** is a [kaiHEN](https://github.com/ouncebrew/kaihen) plugin for the Nintendo Switch 2 that runs inside games. It measures a game's frame rate and the resolutions it draws at, so overlays such as [Status Monitor](https://github.com/ppkantorski/Status-Monitor-Overlay) can show them.

The name is a nod to [SaltyNX](https://github.com/masagrator/SaltyNX), whose NX-FPS does the same job on the original Switch. The rules for which resolutions count come from there.

---

## Features

- **Game FPS:** counts every picture the game shows and publishes the frame rate, along with the last ten frame times.
- **Game resolution:** publishes the sizes the game draws at, and how often it uses each one.
- **Switch 1 and Switch 2 games:** made for 64-bit games of both consoles, running on Switch 2.
- **Light on the game:** most games get no extra thread. Resolutions are only counted for one picture in eight.
- **Only measures:** it doesn't change a game's frame rate or resolution.
- **A normal plugin:** it has its own folder in `/kaihen/plugins/` and doesn't replace any kaiHEN file.
- **On and off:** can be turned on and off from [ovl-sysmodules](https://github.com/ppkantorski/ovl-sysmodules) in [Ultrahand](https://github.com/ppkantorski/Ultrahand-Overlay).

---

## Requirements

- A Switch 2 with a [kaiHEN](https://github.com/ouncebrew/kaihen) version that supports `"attach": true` in a plugin's `toolbox.json` ([kaiHEN PR 86](https://github.com/ouncebrew/kaihen/pull/86)).
- `[modules] attach` turned on in kaiHEN's settings, which is the default.
- An overlay that reads Light Salt, such as a Status Monitor version that supports it. Light Salt shows nothing on its own.

> **Warning:** don't install Light Salt on an older kaiHEN. It would try to start Light Salt as a normal program, which can hold up startup.

---

## Installation

1. Download the latest release zip from [Releases](https://github.com/ppkantorski/light-salt/releases/latest) and extract it to the root of your SD card.
    - It already has the right folder layout (`kaihen/plugins/light-salt/`).
2. If a game is running, close it.
3. Start a game and open Status Monitor. The game's FPS and resolution show up there.

### Turning it off

Turn Light Salt off in ovl-sysmodules, or create an empty file at `/kaihen/plugins/light-salt/flags/manual.flag`. A game picks up the change the next time it starts.

To uninstall it, close the game and delete `/kaihen/plugins/light-salt/`.

---

## File Layout

```
sdmc:/
└── kaihen/
    └── plugins/
        └── light-salt/
            ├── light-salt.nso      ← the module kaiHEN adds to games
            ├── toolbox.json        ← tells kaiHEN to add it to games
            └── flags/
                └── manual.flag     ← only there while Light Salt is off
```

---

## Good to Know

- **32-bit games** aren't supported.
- **Homebrew** doesn't run Light Salt. kaiHEN's own homebrew loader keeps the frame rate for homebrew.
- **Some games may show no resolution** if they set up their graphics in a way Light Salt doesn't recognize.
- **Full module slots:** a game has ten `subsdk` slots. If the game, its mods and other plugins use them all, Light Salt is left out and the game still starts.
- **FPS Unlocker:** don't use it together with Light Salt. It installs its own frame counter.

---

## How It Works

kaiHEN adds `light-salt.nso` to the game as one more `subsdk` module. It sets itself up before the game's own code starts, then returns.

- **Frame rate:** Light Salt points the game's calls to the SDK's "show this picture" function at a small counter, which then calls the real function. If a game has no such calls, it looks for NVN's present functions instead. Some games only fill those in later, and they get one low-priority thread that checks for them every 50 ms.
- **Resolution:** the NVN functions that set render targets, viewports and scissors are watched the same way. The real functions always get the game's own arguments.
- **Safety:** a game module that doesn't look as expected is left alone.

### Reading the data

Light Salt publishes two blocks at the start of its read-write data. Other tools can find them by their magic and read them through `ro:dmnt`.

| Block | Magic | Version | Contents | Layout |
|---|---|---|---|---|
| Frame rate | `HKFPS001` | 2 | FPS, picture count, last ten frame times | [`source/fps.h`](source/fps.h) |
| Resolution | `GAMRES01` | 4 | Render target and viewport sizes, with how often each is used | [`source/res.h`](source/res.h) |

The resolution block is `0x80` bytes after the frame rate block, whose `res_offset` says so. `seq` is odd while a block is being written, so read it before and after.

---

## Building from Source

### Prerequisites

- [devkitPro](https://devkitpro.org) with `devkitA64`
- `libounce`, installed in `$DEVKITPRO/libounce`
- The `libkaihen` folder from [kaiHEN](https://github.com/ouncebrew/kaihen)

### 1. Clone

```sh
git clone https://github.com/ppkantorski/light-salt.git
git clone https://github.com/ouncebrew/kaihen.git
cd light-salt
```

### 2. Build

```sh
export DEVKITPRO=/opt/devkitpro
make ounce KAIHEN_LIB=../kaihen/libkaihen
```

The output is in `out/`, laid out like the SD card. Copy its contents to the root of your card.

---

## Contributing

Contributions are welcome. Open an [issue](https://github.com/ppkantorski/light-salt/issues/new) or send a [pull request](https://github.com/ppkantorski/light-salt/compare).

[![ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/X8X3VR194) [![sponsor](https://github.com/ppkantorski/ppkantorski/raw/refs/heads/main/.pics/sponsor-icon.png)](https://github.com/sponsors/ppkantorski)

---

## Credits

- [SaltyNX and NX-FPS](https://github.com/masagrator/SaltyNX) by masagrator, for the idea and the resolution rules.
- [kaiHEN](https://github.com/ouncebrew/kaihen) by ouncebrew, whose attach module Light Salt is based on.

---

## License

Copyright © 2026 ouncebrew

Copyright © 2026 ppkantorski

Licensed under the [GPLv2 License](LICENSE).
