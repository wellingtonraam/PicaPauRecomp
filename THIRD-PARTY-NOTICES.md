# Third-party notices

The Windows release bundles the components below. The full licence texts are
in the release's `licenses/` folder. The exact MSYS2 package versions and their
source archives are listed in `licenses/msys2/packages.tsv`.

## Engine and UI (compiled from source into the game)

| Component | Licence | Notes |
|---|---|---|
| segagenesisrecomp (runtime + recompiler) | PolyForm Noncommercial 1.0.0 | Copyright (c) 2026 Matthew Stan. Non-commercial use only. `licenses/segagenesisrecomp/` |
| recomp-ui | MIT | Copyright (c) 2026 Matthew Stanley. `licenses/recomp-ui/LICENSE` |
| ymfm | BSD-3-Clause | YM2612 FM synthesis |
| superzazu/z80 | MIT | Z80 sound CPU |
| clowncommon | ISC | |
| minicoro | Unlicense OR MIT-0 (LuaCoco-derived assembly: MIT) | |
| tomlc99 | MIT | inside the recompiler |
| xxHash | BSD-2-Clause | notice in `licenses/segagenesisrecomp/THIRD-PARTY-LICENSES.md` |
| recomp-net | MIT | |
| Dear ImGui | MIT | inside recomp-ui |
| stb_image / stb_truetype / stb_image_write | Public domain or MIT | inside recomp-ui |
| tinyfiledialogs | zlib | inside recomp-ui |
| Lato, Noto Sans Symbols 2 | SIL Open Font License 1.1 | `licenses/recomp-ui/fonts-NOTICE.md` |
| OpenMoji | CC BY-SA 4.0 | © OpenMoji Project. `licenses/recomp-ui/fonts-NOTICE.md` |

## Runtime DLLs next to the game

| Component | Licence |
|---|---|
| SDL2 (sdl2-compat) and SDL3 | zlib |
| libgcc_s_seh-1.dll, libstdc++-6.dll | GPL-3.0 with GCC Runtime Library Exception 3.1 |
| libwinpthread-1.dll | MIT AND BSD-3-Clause |
| libiconv-2.dll | LGPL-2.1-or-later |

## Bundled compiler (used on the player's computer to build the game)

`kit/mingw64` is an unmodified subset of the MSYS2 MinGW-w64 packages:

| Package | Licence |
|---|---|
| gcc (gcc.exe, g++.exe, cc1.exe, collect2.exe, libgcc) | GPL-3.0-or-later WITH GCC-exception-3.1 |
| binutils (as.exe, ld.exe) | GPL-3.0-or-later |
| mingw-w64 headers and CRT | ZPL-2.1 and permissive notices |
| gmp | LGPL-3.0-or-later / GPL-2.0-or-later |
| mpfr, mpc | LGPL-3.0-or-later |
| isl | MIT |
| gettext-runtime (libintl), libiconv | LGPL-2.1-or-later |
| zlib | zlib |
| zstd | BSD-3-Clause OR GPL-2.0-or-later |
| winpthreads | MIT AND BSD-3-Clause |
| windows-default-manifest | Public domain |

### Source code offer (GPL / LGPL)

Each tagged release has an asset named `PicaPauRecomp-v<version>-toolchain-sources.zip`. It holds the exact MSYS2 source packages (`*.src.tar.zst`) of every GPL/LGPL component in that release. The same archives can also be downloaded from the addresses in `licenses/msys2/packages.tsv`. The binaries are unmodified MSYS2 builds.

## The game

*Férias Frustradas do Pica-Pau* and its characters belong to their respective rights holders. No part of the game is distributed: the player supplies their own cartridge dump. The game code is generated and compiled locally on the player's computer.
