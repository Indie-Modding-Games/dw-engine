# dwe (Digimon World 1 Engine)

**Play a classic late-1990s creature-raising RPG on a modern PC, from your own disc, with online play and mods.**

[![Latest release](https://img.shields.io/github/v/release/Indie-Modding-Games/dw-engine?label=latest%20release)](https://github.com/Indie-Modding-Games/dw-engine/releases/latest)
[![Discord](https://img.shields.io/badge/discord-join-5865F2)](https://discord.gg/MyJ2tMvZym)
[![Docs](https://img.shields.io/badge/docs-online-2f855a)](https://indie-modding-games.github.io/dw-engine/)
[![License: MIT](https://img.shields.io/github/license/Indie-Modding-Games/dw-engine)](LICENSE)

<p align="center">
  <img src="https://raw.githubusercontent.com/Indie-Modding-Games/dw-engine/bb1f653547528de798cfee205558278092851b40/launcher.png" alt="The dwe launcher" width="800">
</p>

dwe is a native C++26 reimplementation of the game, built for PC and modding. It keeps the original game's look and
behavior on a new engine, with editable content packs and Lua scripting. The whole original story is playable from the
title screen to the credits; the project is in preview, on its way to 1.0.0. `dwe` is a working name.

No original assets, code or data are distributed. Each player supplies their own disc, and the `dwx` tool converts
it locally. See the [asset policy](https://indie-modding-games.github.io/dw-engine/legal/assets). This is an
independent project, unaffiliated with and not endorsed by the original rights holders.

## Play in 3 steps

1. **Download the launcher** from the [releases](https://github.com/Indie-Modding-Games/dw-engine/releases) page.
2. **Pick your own disc.** The launcher reads it on your computer; nothing is uploaded.
3. **Play.** The launcher installs the game and keeps it up to date.

Details: [Linux beta](https://indie-modding-games.github.io/dw-engine/guides/beta-linux),
[Windows and macOS beta](https://indie-modding-games.github.io/dw-engine/guides/beta-windows-macos).

## What you get

- The whole original story, from the title screen to the credits.
- Twenty-seven languages: English, Spanish, Portuguese (Brazil and Portugal), French, German, Italian, Catalan, Dutch,
  Polish, Turkish, Greek, Serbian, Russian, Ukrainian, Chinese (simplified and traditional), Korean, Japanese,
  Vietnamese, Indonesian, Malay, Filipino, Swedish, Danish, Norwegian and Finnish.
- Four interface skins, from the original look to a modern one.
- Online versus and online co-op for up to four players.
- Optional improvements on top of the original game, such as extra graphics settings and a reworked shop job that can
  be switched back to the original.
- Mod packs with content and Lua scripts; see the
  [modding docs](https://indie-modding-games.github.io/dw-engine/modding/).
- Linux, Windows and macOS, plus an Android app.

## Community

Join the [Discord](https://discord.gg/MyJ2tMvZym) to ask for help, share your games and follow the project.

To report a bug, press **F12** in the game: it saves a report with a screenshot and the game state
([how it works](https://indie-modding-games.github.io/dw-engine/getting-started/play#report-a-bug)). Send it on the
Discord or open an [issue](https://github.com/Indie-Modding-Games/dw-engine/issues) with the report attached.

## Develop

On Linux with Git, Docker and a Vulkan 1.3 driver:

```bash
packages/tooling/dev.sh image && packages/tooling/dev.sh configure && packages/tooling/dev.sh build
packages/tooling/dev.sh run --content /path/to/extracted-content
```

[Setup](https://indie-modding-games.github.io/dw-engine/getting-started/setup) and
[running the game](https://indie-modding-games.github.io/dw-engine/getting-started/play) explain the environment and
how to extract your disc.

The launcher, the map editor and the versus signaling server live in their own repositories:
[dw-launcher](https://github.com/Indie-Modding-Games/dw-launcher), [dw-mapper](https://github.com/Indie-Modding-Games/dw-mapper)
and [dw-signal](https://github.com/Indie-Modding-Games/dw-signal).

## Documentation

The documentation (in English and Spanish) is at <https://indie-modding-games.github.io/dw-engine/>: architecture,
modules, formats, guides and the [roadmap](https://indie-modding-games.github.io/dw-engine/roadmap). To contribute,
read [how to contribute](https://indie-modding-games.github.io/dw-engine/contributing).

## License

The code is released under the [MIT License](LICENSE). Third-party dependencies keep their own licenses; original
game content is governed by the [asset policy](https://indie-modding-games.github.io/dw-engine/legal/assets).
