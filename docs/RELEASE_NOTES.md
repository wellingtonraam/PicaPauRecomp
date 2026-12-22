The native PC version of the Brazilian Mega Drive game *Férias Frustradas do Pica-Pau*, starring Woody Woodpecker, now with optional gameplay improvements.

**You need your own dump of the original cartridge** (Brazil, `GM T-274016-00`, 1 MB, CRC32 `7B2E416D`). No ROM and no code generated from it is included.

### What's new in 1.1.7
**Gameplay**
- **Hold to attack:** Woody Woodpecker no longer takes damage from an enemy his peck has just beaten, such as the mole in the first stage. This came in with 1.1.6. Enemies he did not hit still hurt him.
- **Modern attack:** the longer reach now goes the way he pecks. It used to go to the right even when he faced left or pecked up or down. It also no longer makes him touch enemies in the first instant of a peck, before the peck can hit.

### New in 1.1.6
**Gameplay**
- **Hold to attack:** holding the attack button next to an enemy no longer makes Woody Woodpecker immune until the button is released. The peck is cut short as soon as an enemy touches him, the hit lands at once, and the pecks go on while the button is held.
- **Modern jump:** a running jump can now be steered too. Holding back brakes and turns him in the air; before, the running speed was too high for the air brake to show.
- **Vibrate on damage:** some controllers can't vibrate in the mode they are connected in (an 8BitDo Ultimate 2C over Bluetooth, for one). Connect those with the USB receiver or a cable, in X-input mode. The log now says so when a controller refuses to vibrate.

### New in 1.1.5
**Gameplay** (options under **Mods → Woody Woodpecker: gameplay**, or **Esc** during the game):
- **Modern jump, redone:** now in the style of Super Mario Bros. 3. Hold the button longer to jump higher, he rises slowly and falls fast, you can steer and brake in the air, jump just after leaving a ledge, and a press just before landing jumps on landing. The old Super Mario World style jump is gone.
- **Modern attack** (was Larger attack reach): fixes the collision mistakes of the old gameplay; the peck reaches enemies in front of the beak.
- **Special attack button:** one button does the special attack, which the original game needs A and B pressed together for (Y on the controller by default).
- **Run button:** hold B while walking to run, instead of tapping forward twice.
- **Vibrate on damage:** the controller vibrates when Woody Woodpecker is hit. On by default.

**Controller**
- New layout: A jumps and X pecks; LB and RB also peck and jump. Save and load state moved to LT and RT. Existing settings are moved once; any later change under Controls is kept.
- The menu works with a controller: tap Back/View (Select) to open it, d-pad or left stick to move, A to accept, B to go back.

**Menu**
- Long option descriptions are shown in full, over several lines, and an arrow shows when more options are below.
- Accented letters show as plain letters instead of disappearing.

### New in 1.1.4
- **Save states fixed:** loading a state no longer breaks the game. A save is now taken at the end of a gameplay frame, the only point the game can safely resume from, so it can take a moment and only works during play. Loading puts you back exactly where you saved. States saved with older versions can't be loaded; save again.

### New in 1.1.3
- **Setup launcher details:** the PicaPauRecomp.exe in the zip (the setup launcher that builds the game from your ROM) now carries the Windows version record and an application manifest (runs as the normal user, never asks for administrator rights). This makes it look less like an unknown program to antivirus heuristics.

### New in 1.1.2
- **Remaster after a checkpoint:** after dying and coming back at a checkpoint, widescreen and the remaster effects kept switching off until the next stage. They now stay on, at any checkpoint.
- **English names:** the English text now calls the hero Woody Woodpecker (the options are under **Woody Woodpecker: remaster** and **Woody Woodpecker: gameplay**). The Portuguese text keeps Pica-Pau.
- **Program details:** the .exe now carries the Windows version record (product name, version, description) shown under Properties > Details.
- **Remaster in the vertical stage:** the stage that scrolls up and down was always shown in the original 4:3 picture. It now gets widescreen and the effects too.
- **Object preview in the margins:** items and some other objects were drawn as coloured noise in the side margins. They are no longer previewed; enemies such as the dog still are.

### New in 1.1.1
- **Language choice:** a new **Idioma / Language** box at the bottom of the launcher switches between Auto (follows Windows), Português and English, right away. The choice is saved.
- **Text fixes:** headings with accents (VÍDEO, ÁUDIO) no longer show "??"; the "Configurações" button is no longer cut off; the ROM line, the 3/6-button pad choice and the Widescreen, diagnostics and audio features are now translated too.

### New in 1.1.0
**Gameplay improvements.** Each one is an option and all of them are **off by default**. Turn them on in the launcher under **Mods → Woody Woodpecker: gameplay**, or press **Esc** during the game.
- **Larger attack reach:** the peck hits a 15×15 px area at the beak instead of a 5×5 px spot, so you no longer have to walk into enemies to hit them. Woody Woodpecker's own hit area and the enemies' areas do not change.
- **Modern jump:** air control like Super Mario World. In the air, Woody Woodpecker moves while you hold a direction, stops when you let go and turns when you reverse. There is no more slingshot launch, and a short press gives a short hop. A full jump keeps the original height and distance.
- **Hold to attack:** keep the attack button held and Woody Woodpecker keeps pecking, with no pause between pecks.
- **Jump on press:** holding the jump button no longer makes him jump again on landing. Release the button and press it again to jump.

**Also new**
- The remaster effects now work in the original 4:3 too, not only in widescreen.
- The launcher, the in-game menu, the option texts and the installer are in Brazilian Portuguese when Windows is in Portuguese, and in English otherwise.
- New program icon and cover art.

Save states and rewind still work exactly with every option. Both netplay players need the same options.

### Install or update
1. Download `PicaPauRecomp-v…-windows-x64.zip` below.
2. Extract the whole zip anywhere. To update, extract it over the old folder or into a new one.
3. Open `PicaPauRecomp.exe`.
4. Click **Select ROM…** and pick your dump.

The ROM is checked and the game is built on your PC in about a minute, then it starts. Your settings and saves are kept.

### Files
- `PicaPauRecomp-v…-windows-x64.zip`: the game launcher, the prebuilt engine and a bundled compiler.
- `PicaPauRecomp-v…-toolchain-sources.zip`: the source code of the bundled GPL/LGPL toolchain, as its licences require. Players don't need it.
- `SHA256SUMS.txt`: checksums.

See the [README](https://github.com/wellingtonraam/PicaPauRecomp#readme) for details, credits and legal notices. This is a non-commercial fan project, not affiliated with the rights holders.
