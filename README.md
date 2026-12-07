# Diablo Zero

Diablo and Hellfire on the CardputerZero. DevilutionX 1.5.5, SDL2, no GPU.

![The home screen tile](port/diablo.png)

## Status

Runs on the device. Tristram at 33 fps, one core, 30 MB of RAM. The mouse
walks and fights, the keys open the inventory, the character sheet and the
map.

The game draws 640x340 and the panel shows it at exactly half size, so the
pixels are sharp and the game's 12 px font is 6 px on the panel. The menus
and dialogs keep their size and are tightened where a 340 row screen has
no room: the main menu is one font step down, the hero screen moves its
buttons up.

The bottom bar is not the 640x128 art: it is 640x40 rows, one row of
controls. A health bar, the belt and a mana bar, nothing else. The keys
open every panel, so the bar carries no buttons. On the 320x170 panel the
bar is 20 rows tall, and the world gets the other 150.

The 640x340 screen has no room for both the bar and the 352 row side
panels. While the inventory, the character sheet, the spellbook or the
quests are open, the side panel covers the screen, the bar is not drawn,
and the strip under the world is left in the bar's stone.

## What this is

DevilutionX keeps its 640x480 screen. `Source/platform/gh0st` scales every
frame onto the device's 320x170 panel, and waits on the panel driver's
present ioctl so the picture never tears. Keys and mice come from evdev
into SDL: no X, no KMS, no SDL video driver. Sound is SDL2 on PipeWire.

The keyboard and the mouse are the game's, through the shell's Direct
keyboard grant. The shell draws no cursor and keeps the screen on while
the game runs.

| | |
|---|---|
| Engine | DevilutionX 1.5.5, SDL2 software rendering |
| Screen | 640x340 scaled to the 320x170 panel, exactly half |
| Frame rate | the panel's 50.6 Hz is the ceiling |
| Sound | SDL2, PipeWire |
| Multiplayer | off in this build |

## Game data

The game's data is not in this repo. Put one of these in
`~/Games/Diablo/`:

- `DIABDAT.MPQ`, from a retail CD, GOG or Steam install of Diablo 1. The
  capitals matter.
- `spawn.mpq`, the free shareware build. Lower case. Two dungeon levels,
  enough to try the port.

`GH0ST_DIABLO_DIR` points the launcher at another folder.

Hellfire needs `hellfire.mpq`, `hfmonk.mpq`, `hfmusic.mpq` and
`hfvoice.mpq` beside them.

Copying the file over SSH:

```sh
scp DIABDAT.MPQ <user>@<device>:Games/Diablo/
```

## Build

Needs Docker. The container is `debian:trixie` for arm64, the device's own
base, so the binary links the SDL2 the image ships.

```sh
./build.sh
```

The script fetches DevilutionX at the 1.5.5 tag, applies
`port/0001-gh0st.patch` and builds `out/`. `devilutionx.mpq`, the engine's
own fonts and menus, comes from the upstream 1.5.5 release: Debian's
`smpq` cannot write an MPQ on arm64.

## Install

On the device, as the user:

```sh
./install.sh
```

It installs:

- `/usr/lib/gh0st/diablo`: the engine, `devilutionx.mpq` and the default
  `diablo.ini`.
- `/usr/bin/gh0st-diablo`: the launcher.
- `/usr/share/APPLaunch/applications/diablo.desktop`: the home tile.
- `/usr/share/APPLaunch/share/images/diablo.png`: the icon.

On the first start the shell asks for Direct keyboard. Choose Always.
Without it the app does not start.

## Keys

The layout is the device's own, US, no Fn needed for the letters.

| Key | Action |
|---|---|
| Mouse left | Walk, attack, use |
| Mouse right | Cast, talk, pick up |
| I, C, Q, B | Inventory, character, quests, spellbook |
| 1 to 8 | Belt |
| S | Speedbook |
| F5 to F8 | Quick spell |
| Fn+2, Fn+3 | Quick save, quick load |
| Tab | Automap |
| Alt | Show items on the ground |
| Esc | Game menu, where Save and Quit live |

Fn+1 to Fn+0 send F1 to F10, and Fn+O and Fn+P send F11 and F12. Tab is
also the shell's lock when held three seconds; a tap is the automap.

There is no pointer on the device. Plug a mouse into the USB-A port, or
pair one in Settings > Bluetooth before the start. A keyboard and a
gamepad work the same way.

`GH0ST_DIABLO_MOUSE=1.0` to `4.0` changes the pointer speed; the default
is 2.0, because one panel width of travel covers two game screens.

## Screen

`[Graphics] Width=640 Height=340` in `diablo.ini` is the whole trick: the
panel is 320x170, so the frame halves into it with no distortion and no
dropped glyph rows. Anything with `Height=480` squashes four rows into
one and is unreadable.

`GH0ST_DIABLO_SCALE=fit` letterboxes instead of filling.

The UI patches are in `port/0001-gh0st.patch`:

- `utils/ui_fwd.h`: `IsSmallScreen()`, for a screen that cannot hold the
  640x480 layout.
- `DiabloUI/mainmenu.cpp`: the six items in a 30 px font on a small
  screen, so the last one is not under the panel.
- `DiabloUI/hero/selhero.cpp`: the class list and its OK and Cancel moved
  up 75 rows.
- `DiabloUI/selok.cpp`, `selyesno.cpp`: the buttons moved up 20 rows.
- `control.cpp`: the side panels start at row 0 instead of a negative one.
- `control.cpp`: the bar is 640x40 on a small screen, with the orbs
  replaced by two bars (a level and its numbers) and no panel buttons.
- `inv.cpp`: the belt is one row of slots on the bar's stone, drawn where
  it is clicked. Item sprites are drawn from their bottom edge, so the
  icon's point is the cell's foot, not its top.
- `engine/render/scrollrt.cpp`: while a side panel is open, the bar is not
  drawn and the strip below the view keeps the bar's stone.

## Testing on the device

The scripts here drive a device over SSH:

- `GH0ST_HOST=user@device scripts/shot.sh out.png` reads the panel and
  writes a PNG. The shell's `gh0st screenshot` needs a yes on the screen;
  this reads `/dev/fb_lcd` directly, so it also works with no shell up.
- `scripts/device-input.py` creates a uinput keyboard and mouse on the
  device and plays a script of keys and clicks. It needs root. The shell
  ignores a synthetic keyboard, so use it against the game, not the home
  screen.

Stop the shell first: `systemctl --user stop gh0st`. The shell owns the
backlight, and stopping it while the screen is dimmed leaves the panel
dark: `echo 255 | sudo tee /sys/class/backlight/backlight/brightness`.

## Saves and settings

- Settings: `~/.config/gh0st-diablo/diablo.ini`, written once from the
  default in `port/diablo.ini`, then the game's own menu owns it.
- Saves: `~/.local/share/gh0st-diablo/`.

Not under `~/.config/gh0st` or `~/.local/share/gh0st`: those are the
shell's own, and the sandbox shows them read-only. An app's data sits
beside them, named after it.

The shell closes an app with SIGTERM. Save first: Esc, then Save Game, or
Fn+2.

## Limits

- Software rendering, one core. The vc4 GPU is idle: GL on this panel
  would need an offscreen EGL surface and a readback.
- 512 MB of RAM, so the retail data's cinematics and music stream instead
  of loading whole.
- Multiplayer is off: `NONET` in `CMake/platforms/gh0st.cmake`.
- The panel is 320x170 and the game's text was made for 640x480.

## Licence

DevilutionX is under the Sustainable Use License, and this port links into
it. The launcher, the icon and the platform files here follow it.
