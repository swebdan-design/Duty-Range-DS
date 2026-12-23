# Duty Range

A law enforcement firearms and pursuit simulator for Nintendo DS, by Dan Schwebel.

Play it: open `dist/DutyRange.nds` in melonDS or DeSmuME, or copy it to a flashcart.
Tested in DeSmuME only, not yet on a real DS.

![Screens](docs/screens.png)

## Controls

| On foot | |
|---|---|
| Stylus | Aim |
| L or R | Fire |
| D-pad (or A B X Y) | Walk |
| WEAPON / SIGHTS | Swap between handling the weapon and aiming |
| SELECT | Challenge, or reset the target |
| START | Pause |

Reload: drag the magazine out, drag a fresh one from the pouch to the magwell, then pull the slide or charging handle back and let go.

| Driving | |
|---|---|
| D-pad left/right, or turn the wheel with the stylus | Steer |
| R | Accelerate |
| L | Brake. In Assisted, press again when stopped to reverse |
| SELECT or RADIO | Talk to VKG (radio) |
| LIGHTS, SIREN, END IT | Touch buttons |

## Build

Needs [BlocksDS](https://blocksds.skylyrac.net): `make`. `make assets` also redraws the art (node, playwright, python3, numpy, pillow). The cars, cockpit, trees, houses and range surfaces are Blender models built by script in `tools/art/blender` (`pip install bpy`): `export.py` renders a car's paint, low-poly mesh and turntable, `world.py` renders everything else, then `pack_cars.py` and `pack_world.py` turn the renders into DS data in `gfx/`.
Tests: `tests/vehicle_test.c` checks the car physics, and `tests/play.py <mode> <weapon or car>` plays the ROM in py-desmume.

Design notes and sources: [docs/DESIGN.md](docs/DESIGN.md). Sound credits: [assets/sfx/CREDITS.md](assets/sfx/CREDITS.md).

Choose **Assisted** (holds the lane, slows for bends, emergency braking) or **Simulator** (no help) when you pick a car.

Unofficial. Not endorsed by, or connected to, the NSW Police Force or any manufacturer. Not a substitute for real training.
