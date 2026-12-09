# Férias Frustradas do Pica-Pau — native PC version

**English** · [Português](README.pt-BR.md)

A native Windows version of the Brazilian Mega Drive game *Férias Frustradas do Pica-Pau*, made by static recompilation: the cartridge's 68000 code is translated to C and compiled for the PC. It runs at 60 fps in a resizable window or full screen, with optional widescreen and modern visual extras.

**You need your own copy of the original cartridge (ROM).** The game is not included here and never will be.

![Gameplay in widescreen with the FPS counter on](docs/screenshots/gameplay.png)

## Install and play (no programming needed)

1. Download `PicaPauRecomp-v…-windows-x64.zip` from the [Releases](../../releases) page.
2. Extract the whole zip to any folder (for example `Documents\PicaPau`).
3. Open `PicaPauRecomp.exe`.
4. On the first run, click **Select ROM…** and pick your dump of the cartridge.
5. Wait about a minute while it is checked and the game is built on your computer. It then starts by itself.

Afterwards, opening `PicaPauRecomp.exe` starts the game straight away. You don't need Python, CMake, Visual Studio or a terminal: everything required is inside the zip.

<p>
  <img src="docs/screenshots/setup.png" width="49%" alt="First-run window">
  <img src="docs/screenshots/setup-progress.png" width="49%" alt="Building with a progress bar">
</p>

### Which ROM?

| | |
|---|---|
| Game | Férias Frustradas do Pica-Pau (Mega Drive, Brazil) |
| Serial / revision | `GM T-274016-00` |
| Size | 1,048,576 bytes (1 MB), no header |
| CRC32 | `7B2E416D` |
| SHA-256 | `c35eb339d94691221220cd3bd6bff577fb981a1a3bffb47782f3b456433bc4ad` |

Files ending in `.md`, `.bin` or `.gen` are accepted. The size, revision and checksums are checked, and a wrong or modified file is refused with an explanation.

### Updating

Download the new zip and extract it (over the old folder, or into a new one). On the next start the game is rebuilt once from your ROM. Your settings, saves, save states, mods and graphics packs are kept.

### Where are my files?

The built game, `settings.ini`, `picapau.ini`, saves and the `graphics_packs` folder live in `%LOCALAPPDATA%\PicaPauRecomp\game`. The **Open data folder** link in the first-run window opens it.

To keep everything next to the program instead (for a USB stick, say), rename `portable.txt.example` to `portable.txt`. Data then goes into a `data` folder beside `PicaPauRecomp.exe`.

### RecompLauncher

The release includes a `recomplauncher.json`, so [RecompLauncher](https://recomplauncher.com) can install it, ask for the ROM, show the build progress and start the game.

## Features

- Native 60 fps, no emulator: the game logic runs as compiled C code.
- Windowed or full screen, any window size, integer or smooth scaling.
- Optional **widescreen**, with the HUD at the screen edges or inside a 16:9 safe area.
- **Pica-Pau: remaster** visual options, all off by default and changing only how the game looks (presentation only):
  - drop shadows for characters, and for trees and ground
  - contact shadows under characters
  - sky gradient, vivid colours and a distance haze
  - soft lighting with a vignette, falling leaves and sparkles, and a glow on items
- An optional FPS counter.
- An in-game menu (Esc) for display, graphics, audio, controls, save states and the remaster options.
- Keyboard and controller support with remapping, and save states.

![Original (top) and with the remaster options (bottom)](docs/screenshots/remaster-before-after.png)

<p>
  <img src="docs/screenshots/shadows.png" width="49%" alt="Scenery shadows">
  <img src="docs/screenshots/ingame-menu.png" width="49%" alt="In-game menu">
</p>

## How it works

- The release holds:
  - the engine, already compiled from source
  - the recompiler (`GenesisRecomp.exe`)
  - a small bundled MinGW-w64 GCC compiler
  - a launcher
- On the first run the launcher:
  1. checks your ROM (size, header revision, CRC32 and SHA-256)
  2. translates the cartridge code to C with the recompiler
  3. compiles it with the bundled GCC, in parallel
  4. links it with the engine
- The result is saved in the data folder, so this happens only once per version.
- No code generated from the ROM is ever distributed.

## Building from source (developers)

You need [MSYS2](https://www.msys2.org/) with the MINGW64 environment.

```sh
pacman -S --needed git mingw-w64-x86_64-{gcc,cmake,ninja,python,SDL2,zlib}
git clone --recursive <this repository>
cd PicaPauRecomp
python tools/dist/apply_patches.py         # engine patches in patches/
# full local build with your ROM in rom/ (ignored by git):
cmake -S . -B build/picapau -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DGENESIS_BUILD_ROM="rom/<your rom>.md" -DGENESIS_BUILD_ROM_PREFIX=picapau \
      -DGENESIS_BUILD_TARGETS=PicaPauRecomp
cmake --build build/picapau
# release zip, without any ROM:
python tools/dist/build_kit.py --build-dir build/kit --out dist/kit
python tools/dist/package.py --kit dist/kit --out dist
```

GitHub Actions (`.github/workflows/release.yml`) does the same on every push without any ROM. For a `v*` tag it creates a draft release, which a maintainer reviews and publishes.

## Credits

- **segagenesisrecomp**: the Mega Drive static recompilation framework and runtime, by Matthew Stan and contributors (PolyForm Noncommercial 1.0.0).
- **recomp-ui**: the launcher and in-game menu UI, by Matthew Stanley (MIT).
- **Tiny Toon Adventures: Acme All-Stars — Native**: its first-run model was the reference for this distribution.
- Third-party libraries: ymfm, superzazu/z80, clowncommon, minicoro, SDL, zlib, Dear ImGui, stb, tinyfiledialogs, the Lato, Noto and OpenMoji fonts, and the MinGW-w64 / GCC / binutils toolchain. See [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).
- Pica-Pau port, remaster options and packaging: Wellington Ramos.

## Legal

- This is a non-commercial fan project. It is not affiliated with, endorsed or sponsored by Tectoy, Sega, Universal Studios or the Walter Lantz estate.
- *Woody Woodpecker / Pica-Pau* and all related characters are trademarks and copyrights of their respective owners.
- *Férias Frustradas do Pica-Pau* is © its respective rights holders.
- This repository and its releases contain no ROM, no game code or data from the cartridge, and no code generated from it. You must own the original cartridge and make your own dump. Do not ask for, or share, ROMs.
- The screenshots show the game running with a legally obtained copy and are included for identification and commentary.
- The project's own code is under the [PolyForm Noncommercial License 1.0.0](LICENSE). The bundled components keep their own licences; see [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) and the `licenses` folder in the release.
