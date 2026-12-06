# Vice City Weapon Wheel

![Weapon wheel in game](docs/showcase.png)

A GTA 5-style weapon wheel for **GTA Vice City on PS2** (NTSC v4.00, SLUS-20552) running in a libretro pcsx2 frontend. It's built for the Davy Jones frontend.

- **Hold LB (L1)** on foot to open the wheel. The game drops to 30% speed while it's open.
- **Right stick** picks a weapon. Its name and ammo show in the middle.
- **Release LB** to equip it. A quick tap of LB still reaches the game as a normal L1.

The tiles are the game's own HUD weapon icons, each a 64x64 tile with the frame and shadow built in. Only the slots you actually have show up.

## How it works

Everything is drawn by the frontend in Direct2D over the game picture, so there are no MIPS code caves and no pnach.

| What | PS2 address |
|---|---|
| Player ped pointer | `*(u32*)0x5D13C0` |
| Weapon slots | ped + `0x41C`, 10 x `0x18` bytes: `type, state, clip, total, ...` |
| Current slot | ped + `0x518` (s8) |
| Game speed | `0x4BAB60` (float) |

Writing the slot byte directly gets undone by the game. To equip, the wheel taps the game's own next-weapon button (R2) until the slot matches. The game then loads the model and plays the normal swap.

## Icons

The icon art belongs to Rockstar, so it isn't in this repo. Extract the icons from your own disc:

```
python tools/extract_icons.py F:\MODELS Assets\Weapons
```

Mount the ISO first. Pillow is required.

The script:
1. Reads `GTA3.DIR`, `GTA3.IMG` and `HUD.TXD` from the disc.
2. Unswizzles the PS2 8-bit textures (PSMT8), fixes the palette (CLUT) order, and writes one PNG per weapon.

PS2 names differ from the PC version, for example `nitestick` for the nightstick.

## Files

- `src/WeaponWheel.cpp`: the Direct2D drawing and the input logic, taken from the frontend. The header comment lists the hooks it needs.
- `tools/extract_icons.py`: the icon extractor.
