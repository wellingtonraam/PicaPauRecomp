# Férias Frustradas do Pica-Pau — native PC version

**English** · [Português](README.pt-BR.md)

This is a native Windows version of the Brazilian Mega Drive game *Férias Frustradas do Pica-Pau*, starring Woody Woodpecker. It was made by static recompilation: the cartridge's 68000 code is translated to C and compiled for the PC. It runs at a steady 60 fps, in a window of any size or full screen. Widescreen, a set of optional "remaster" visuals and optional gameplay improvements are included.

**You need your own copy of the original cartridge (ROM).** The game is not included here and never will be.

![The remaster in 16:9](docs/screenshots/remaster.png)

## Install and play (no programming needed)

1. Download `PicaPauRecomp-v…-windows-x64.zip` from the [Releases](../../releases) page.
2. Extract the whole zip to any folder (for example `Documents\PicaPau`).
3. Open `PicaPauRecomp.exe`.
4. On the first run, click **Select ROM…** and pick your dump of the cartridge.
5. Wait about a minute while the ROM is checked and the game is built on your computer. The game then starts by itself.

From then on, opening `PicaPauRecomp.exe` starts the game straight away. You don't need Python, CMake, Visual Studio or a terminal: everything required is inside the zip.

<p>
  <img src="docs/screenshots/setup.png" width="49%" alt="First-run window">
  <img src="docs/screenshots/setup-progress.png" width="49%" alt="Building, with a progress bar">
</p>

### Which ROM?

| | |
|---|---|
| Game | Férias Frustradas do Pica-Pau (Mega Drive, Brazil) |
| Serial / revision | `GM T-274016-00` |
| Size | 1,048,576 bytes (1 MB), no header |
| CRC32 | `7B2E416D` |
| SHA-256 | `c35eb339d94691221220cd3bd6bff577fb981a1a3bffb47782f3b456433bc4ad` |

Files ending in `.md`, `.bin` or `.gen` are accepted. The size, revision and checksums are checked. A wrong or modified file is refused, with the reason.

### Updating

Download the new zip and extract it, either over the old folder or into a new one. On the next start the game is rebuilt once from your ROM. Your settings, saves, save states, mods and graphics packs are kept.

### Where are my files?

The built game, `settings.ini`, `picapau.ini`, the saves and the `graphics_packs` folder are in `%LOCALAPPDATA%\PicaPauRecomp\game`. The **Open data folder** link in the first-run window opens it.

To keep everything next to the program instead (on a USB stick, for example), rename `portable.txt.example` to `portable.txt`. The data then goes into a `data` folder beside `PicaPauRecomp.exe`.

### RecompLauncher

The release includes a `recomplauncher.json`. With it, [RecompLauncher](https://recomplauncher.com) can install the game, ask for the ROM, show the build progress and start the game.

## The remaster

![Original 4:3 (top) and the remaster in 16:9 (bottom)](docs/screenshots/original-vs-remaster.png)

Every remaster option changes only how the game looks: it is a presentation layer drawn on top of the original picture. The game logic, timing, physics and difficulty are untouched. This was checked by running the same recorded input with the options on and off: both runs execute exactly the same number of game instructions.

You can switch each option on or off:
- in the launcher (**Mods → Woody Woodpecker: remaster**) before playing
- or during the game: press **Esc** and open **Woody Woodpecker: remaster**

Your choices are saved in `picapau.ini`. The screenshots above use the recommended set: everything on except *Bloom* and *Ground contact shadows*.

### Widescreen

The Mega Drive picture is 320 pixels wide (4:3). With widescreen on, the game draws the stage further to the left and right, up to 16:9, so you see more of the level around Woody Woodpecker. Turn it on in the launcher under **Mods → Widescreen**. The other remaster options work with or without it, also in the original 4:3.

### Object preview in the margins

On the Mega Drive, enemies and items only appear when they come within the original 4:3 screen. In widescreen, the margins could show empty ground where an enemy is about to appear. With this option, those objects are already drawn in the margins, inactive, exactly where they will be. When they come into range, the real object appears in the same spot. Nothing pops in out of nowhere, and the game's own spawning is unchanged.

### HUD position

This moves the score, money bag, lives and energy bar. There are three settings:
- **Screen edges** (default in widescreen): to the corners of the wide screen, out of the way of the action.
- **16:9 safe area**: kept inside a centred 16:9 frame, which is handy on ultrawide monitors.
- **Original**: left where the Mega Drive had them.

### Sprite shadows

Characters and objects cast a hard drop shadow: 2 pixels down and to the right, 35% darker and without blur, in keeping with the pixel art. The HUD is left without shadows.

![Sprite shadows off and on](docs/screenshots/feature-shadows.png)

### Scenery shadows

Trees, bushes and the edge of the ground cast the same kind of shadow onto the layers behind them. The stage gains depth, as if the light came from the same place for everything.

![Scenery shadows off and on](docs/screenshots/feature-scenery-shadows.png)

### Sky gradient

The flat sky colour is replaced by a vertical gradient: a deeper blue at the top that fades to a pale tone at the horizon.

![Sky gradient off and on](docs/screenshots/feature-sky.png)

### Vivid colours

Raises colour saturation by 20% and keeps brightness the same. The greens, reds and blues of the cartoon stand out more, closer to the TV cartoon.

![Vivid colours off and on](docs/screenshots/feature-vivid.png)

### Background depth

Adds a light bluish haze to the far layer (mountains and distant trees), as the atmosphere does in real landscapes. The background recedes and the playfield stands out.

![Background depth off and on](docs/screenshots/feature-depth.png)

### Lighting and vignette

A soft light comes from the top left. The top of the screen is a little brighter and the corners are gently darkened. The effect is subtle and gives the picture a more finished look.

![Lighting off and on](docs/screenshots/feature-lighting.png)

### Particles

Falling leaves and small floating sparkles drift across the stage. They are decorative only and never touch the gameplay.

![Particles off and on](docs/screenshots/feature-particles.png)

### Bloom (optional, off in the recommended set)

A soft glow around the brightest sprite pixels, such as items and coins.

![Bloom off and on](docs/screenshots/feature-item-glow.png)

### Ground contact shadows (optional, off in the recommended set)

An oval shadow on the ground under each character. It shrinks when they jump, which helps you judge landings.

![Ground contact shadows off and on](docs/screenshots/feature-contact-shadows.png)

### FPS counter

Shows the real frame rate (averaged over half a second) in the top-right corner, on every screen. It is off by default.

![FPS counter](docs/screenshots/remaster-fps.png)

## Gameplay improvements

The game's most common complaints, fixed as options. Unlike the remaster, these change how the game plays, so they are all **off by default** (except the vibration) and the original game is one click away. Turn them on:
- in the launcher (**Mods → Woody Woodpecker: gameplay**) before playing
- or during the game: press **Esc** and open **Woody Woodpecker: gameplay**

### Modern attack

Fixes the collision mistakes of the old gameplay. In the original, the peck only hits in a 5×5 pixel spot at the tip of the beak, while enemies are their whole sprite, so you have to walk into an enemy to hit it. With this option the peck hits a 15×15 pixel area at the beak. Only the peck grows: the area where Woody Woodpecker gets hurt and the enemies' areas stay the same.

### Modern jump

Adapts Woody Woodpecker's jump to modern gameplay, in the style of Super Mario Bros. 3:
- holding the button longer jumps higher; a quick tap gives a short hop
- he rises slowly and falls fast
- in the air you can steer and brake, and he keeps his speed when you let go
- you can still jump a moment after walking off a ledge, and a press just before landing jumps as soon as he lands
- each jump needs a new press

On the ground he still walks the original way.

### Hold to attack

Holding the attack button keeps Woody Woodpecker pecking, one peck right after the other. The original stops for about a third of a second between pecks.

### Jump on press

In the original, holding the jump button makes Woody Woodpecker jump again every time he lands. With this option a new jump needs a new press: release the button and press it again.

### Special attack button

In the original game the special attack needs two buttons pressed together (A+B). This option lets you pick one button that does it alone: the controller's Y button by default (triangle on PlayStation, the A key on the keyboard); X, Y, Z or Mode of the Mega Drive pad can be picked. The game only has the special in the second and third stages; elsewhere A+B, and so this button, does nothing, as in the original.

### Run button

In the original, Woody Woodpecker runs when you tap forward twice. This option gives running its own button: hold B on the controller (circle on PlayStation, Z on the keyboard) while walking. The double tap still works.

### Vibrate on damage

The controller vibrates when Woody Woodpecker is hit. It is on by default.

### Controller

- A (cross) jumps and X (square) pecks; LB and RB also peck and jump.
- LT saves a state and RT loads it (hold to load). These shortcuts can be changed in the launcher.
- Every button can be rebound under Controls.

## In-game menu and launcher

- Press **Esc** at any time to open the menu (on a controller, tap **Back/View**, the Select button), with these sections:
  - Display, Graphics, Audio and System
  - Controls (keyboard and controller remapping)
  - Save states
  - Woody Woodpecker: remaster
  - Woody Woodpecker: gameplay
- On a controller: d-pad or left stick to move, A to accept, B to go back, Back/View to close.
- Changes apply immediately.
- The launcher that opens before the game has the same options, plus window size, full screen, integer or smooth scaling, and Widescreen.
- Language: pick it in the **Idioma / Language** box at the bottom of the launcher (Auto, Português or English). Auto follows Windows: Brazilian Portuguese when Windows is in Portuguese, English otherwise. The choice is saved in `picapau.ini`.

![In-game menu](docs/screenshots/ingame-menu.png)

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
- The result is kept in the data folder, so this happens only once per version.
- No code generated from the ROM is ever distributed.

## Building from source (developers)

You need [MSYS2](https://www.msys2.org/) with the MINGW64 environment.

```sh
pacman -S --needed git mingw-w64-x86_64-{gcc,cmake,ninja,python,SDL2,zlib}
git clone --recursive https://github.com/wellingtonraam/PicaPauRecomp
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

GitHub Actions (`.github/workflows/release.yml`) builds the release zip on every push, without any ROM. Pushing a `v*` tag publishes a GitHub release with the zip, the toolchain sources and the checksums.

## Credits

- **segagenesisrecomp**: the Mega Drive static recompilation framework and runtime, by Matthew Stan and contributors (PolyForm Noncommercial 1.0.0).
- **recomp-ui**: the launcher and in-game menu UI, by Matthew Stanley (MIT).
- **Tiny Toon Adventures: Acme All-Stars — Native**: its first-run model was the reference for this distribution.
- Third-party libraries: ymfm, superzazu/z80, clowncommon, minicoro, SDL, zlib, Dear ImGui, stb, tinyfiledialogs, the Lato, Noto and OpenMoji fonts, and the MinGW-w64 / GCC / binutils toolchain. See [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).
- Port, remaster and packaging: Wellington Ramos.

## Legal

- This is a non-commercial fan project. It is not affiliated with, endorsed by or sponsored by Tectoy, Sega, Universal Studios or the Walter Lantz estate.
- *Woody Woodpecker / Pica-Pau* and all related characters are trademarks and copyrights of their respective owners.
- *Férias Frustradas do Pica-Pau* is © its respective rights holders.
- This repository and its releases contain no ROM, no game code or data from the cartridge, and no code generated from it. You must own the original cartridge and make your own dump. Please don't ask for ROMs or share them.
- The screenshots show the game running from a legally obtained copy. They are included for identification and commentary.
- The project's own code is under the [PolyForm Noncommercial License 1.0.0](LICENSE). The bundled components keep their own licences; see [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) and the `licenses` folder in the release.
