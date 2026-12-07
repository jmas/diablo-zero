# Diablo Zero

Diablo and Hellfire on the Cardputer Zero panel. DevilutionX 1.5.5, SDL2,
no GPU.

![The home screen tile](packaging/diablo/diablo-256.png)

The game draws 640x340 and the panel shows it at exactly half size: sharp
pixels, and the game's 12 px font is 6 px on the panel. The bottom bar is
one row (40 rows of the 340): a health bar, the belt, a mana bar. The keys
open every panel, so the bar carries no buttons. Tristram runs at 33 fps on
one core, 30 MB of RAM.

## Game data

The app ships no game data. Put one of these in `~/Games/Diablo/`:

- `DIABDAT.MPQ`, from a retail CD, GOG or Steam install of Diablo 1. The
  capitals matter.
- `spawn.mpq`, the free shareware build. Lower case. Two dungeon levels,
  enough to try.

Over SSH from the machine that has the file:

```sh
mkdir -p ~/Games/Diablo
scp DIABDAT.MPQ <user>@<device>:Games/Diablo/
```

`GH0ST_DIABLO_DIR` points the launcher at another folder. Hellfire needs
`hellfire.mpq`, `hfmonk.mpq`, `hfmusic.mpq` and `hfvoice.mpq` beside them.

Without the file the app posts a notice and stops.

## Install

Grab the `.deb` from the latest release:

```sh
sudo apt install ./diablo-zero_1.0.0_arm64.deb
```

Then copy the game data as above and start `Diablo Zero` from the home
screen. On the first start, allow **Direct keyboard** with **Always**: the
game reads the device's keys and mice itself.

There is a pointer only if you plug one in: the USB-A port, or Bluetooth
in Settings. A gamepad works too.

From a source tree:

```sh
packaging/diablo/build.sh
sudo packaging/diablo/install.sh
```

## Store

The listing is `app-builder.json`; the app is submitted with `czdev`:

```sh
czdev publish --deb build/diablo-zero_1.0.0_arm64.deb
```

That opens a PR against `CardputerZero/packages`. The listing's
description says where the game data goes, because the Store is the only
page most people read.

## Controls

| Key | Action |
|---|---|
| Mouse left | Walk, attack, use |
| Mouse right | Cast, talk, pick up |
| I, C, Q, B | Inventory, character, quests, spellbook |
| 1 to 8 | Belt |
| S | Speedbook |
| Tab | Automap |
| F5 to F8, Fn+2, Fn+3 | Quick spell, quick save, quick load |
| Esc | Game menu: save, options, quit |

Fn+1 to Fn+0 send F1 to F10. `GH0ST_DIABLO_MOUSE=1.0` to `4.0` changes the
pointer speed; the default is 2.0.

## Screen

`[Graphics] Width=640 Height=340` in `diablo.ini` is the whole trick. The
panel is 320x170, so the frame halves into it with no distortion. Anything
with `Height=480` squashes four rows into one and is unreadable.

The UI patches in `port/0001-gh0st.patch`:

- `utils/ui_fwd.h`: `IsSmallScreen()`, for a screen that cannot hold the
  640x480 layout.
- `DiabloUI/mainmenu.cpp`: the six items in a 30 px font on a small screen.
- `DiabloUI/hero/selhero.cpp`, `selok.cpp`, `selyesno.cpp`: their lists and
  buttons moved up where a 340 row screen has no room.
- `control.cpp`: the bar is 640x40, the orbs become two bars with their
  level and numbers, and the panel buttons go.
- `inv.cpp`: the belt is one row of slots on the bar's stone, drawn where it
  is clicked. Item sprites are drawn from their bottom edge, so the icon's
  point is the cell's foot.
- `engine/render/scrollrt.cpp`: while a side panel is open, the bar is not
  drawn and the strip under the world keeps the bar's stone.
- `platform/gh0st`: the panel and the keys. 640x340 scaled to 320x170, the
  frame written straight to `/dev/fb_lcd` with the panel driver's present
  ioctl, evdev keys and mice pushed into SDL.

## Saves and settings

- Settings: `~/.config/gh0st-diablo/diablo.ini`, written once, then the
  game's own menu owns it.
- Saves: `~/.local/share/gh0st-diablo/`.

Not under `~/.config/gh0st` or `~/.local/share/gh0st`: those are the
shell's own, and the sandbox shows them read-only.

## Build

Needs Docker. The container is `debian:trixie` for arm64, the device's own
base, so the binary links the SDL2 the image ships.

```sh
packaging/diablo/build.sh
packaging/diablo/make-deb.sh out build 1.0.0
```

The script fetches DevilutionX at the 1.5.5 tag, applies
`port/0001-gh0st.patch` and builds `out/`. `devilutionx.mpq`, the engine's
own fonts and menus, comes from the upstream 1.5.5 release: Debian's `smpq`
cannot write an MPQ on arm64.

## Limits

- Software rendering, one core. The vc4 GPU is idle: GL on this panel would
  need an offscreen EGL surface and a readback.
- Single player only: `NONET` in `CMake/platforms/gh0st.cmake`.
- The panel is 320x170 and the game's text was made for 640x480.
- The side panels are 352 rows and the screen 340: their bottom edge is
  clipped by 12 rows.

## Licence

DevilutionX is under the Sustainable Use License, and this port links into
it: see `LICENSE`. Diablo's data is Blizzard's and is not included.
