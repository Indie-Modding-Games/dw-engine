# dw-engine

**The engine behind a classic late-1990s creature-raising RPG, rewritten in C++26 to play it on today's computers and
phones, from your own disc.**

[![Latest release](https://img.shields.io/github/v/release/Indie-Modding-Games/dw-engine?label=latest%20release)](https://github.com/Indie-Modding-Games/dw-engine/releases/latest)
[![Discord](https://img.shields.io/badge/discord-join-5865F2)](https://discord.gg/MyJ2tMvZym)
[![License: MIT](https://img.shields.io/github/license/Indie-Modding-Games/dw-engine)](LICENSE)

### Documentation: [English](https://indie-modding-games.github.io/dw-engine/) · [Español](https://indie-modding-games.github.io/dw-engine/es/)

**Just want to play?** Go to [project-folder.com](https://project-folder.com/): it says what to download and how to
start. This page is for people who come to the code.

## What it does today

The whole original story plays from the title screen to the credits. The project is in preview (0.9), on its way to
1.0.0. On top of the original there is:

- **Your choice of game.** Each new save is either the original game, rules and all, or the version with everything we
  added.
- **Card duels**, against the computer, with packs to open and a builder for your own decks. They are an expansion that
  reads your own disc of the card game.
- **A new world map** with zoom, and weather that changes battles and who you meet.
- **Maps that move and sound**: water, clouds and lights in the maps drawn in layers, and birds, wind and waves around
  you.
- **Online** versus and co-op for up to four players.
- **Four looks** for the menus, from the original to a modern one, and **27 languages**.
- **Mods**: packs with maps, species, stories and rules, and Lua scripts
  ([how to make one](https://indie-modding-games.github.io/dw-engine/modding/)).

It runs on Linux, Windows, macOS and Android 13 or later, with Vulkan 1.3. On a computer with an older graphics card it
falls back to Vulkan 1.2.

No original art, code or data is in this repository. Every player brings their own disc and the `dwx` tool converts it
on their computer ([asset policy](https://indie-modding-games.github.io/dw-engine/legal/assets)). This is an
independent project, not affiliated with or endorsed by the original rights holders.

## Build it

You need Linux, Git, Docker and a graphics driver with Vulkan 1.3; everything else is inside the container.

```bash
git clone https://github.com/Indie-Modding-Games/dw-engine.git && cd dw-engine
git submodule update --init          # the menus, packages/ui_classic
packages/tooling/dev.sh image        # the build container, once
packages/tooling/dev.sh configure    # the first time it builds the libraries too: it takes a while
packages/tooling/dev.sh build
packages/tooling/dev.sh run --content /path/to/extracted-content
```

[Setting up](https://indie-modding-games.github.io/dw-engine/getting-started/setup) goes step by step, and
[running the game](https://indie-modding-games.github.io/dw-engine/getting-started/play) shows how to extract your disc.

## What is in each folder

| Folder | What it is |
| --- | --- |
| `apps/game` | The game program |
| `apps/dwx` | The tool that reads your disc and turns it into open files |
| `apps/sim` | Balance simulations, without a window |
| `apps/docs` | The documentation |
| `packages/engine` | The engine: drawing, sound, input, scripts, network |
| `packages/game` | The rules of the game: raising, battle, story, fishing, cards... |
| `packages/content` | Our own data: packs, texts, translations and their schemas |
| `packages/testing` | Routes that play the game by themselves, and what the tests share |
| `packages/tooling` | `dev.sh`, the checks and the packaging |
| `vendors` | Third-party code |

[The full layout](https://indie-modding-games.github.io/dw-engine/architecture/repository-layout) explains the rest.

## The other repositories

| Repository | What it is |
| --- | --- |
| [dw-launcher](https://github.com/Indie-Modding-Games/dw-launcher) | The launcher: reads the disc, installs the game and keeps it up to date |
| [dw-ui-classic](https://github.com/Indie-Modding-Games/dw-ui-classic) | The menus and the HUD, in their four looks |
| [dw-ui-modern](https://github.com/Indie-Modding-Games/dw-ui-modern) | A second interface, written in React; still on its way |
| [dw-android](https://github.com/Indie-Modding-Games/dw-android) | The game built for Android |
| [dw-mapper](https://github.com/Indie-Modding-Games/dw-mapper) | The map editor |
| [dw-signal](https://github.com/Indie-Modding-Games/dw-signal) | The small server that introduces the players of an online game |

## Help and bugs

Come to the [Discord](https://discord.gg/MyJ2tMvZym) to ask, share or follow along. If something breaks, press **F12**
in the game: it saves a report with a picture and the state of the game. Send it there or in an
[issue](https://github.com/Indie-Modding-Games/dw-engine/issues).

Want to change something? Start with
[how to contribute](https://indie-modding-games.github.io/dw-engine/contributing).

## License

[MIT](LICENSE). Third-party libraries keep their own licenses.
