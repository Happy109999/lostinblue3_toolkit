# Map data - what is known and what is not

## Files that belong to one map (e.g. `lib3 map-files game.nds map13_09` -> 38 files)
| what | where | status |
|---|---|---|
| 3D model + animations | `game_main.dat`: `mapNN_MM.chain.lz` (NSBMD + NSBTA + NSBMA inside) | **decoded**, editable with `chain-unpack/pack` |
| texture | `game_main.dat`: `mapNN_MM.nsbtx.lz` (standard BTX0, separate from the model) | standard Nitro file |
| collision / terrain grid | `game_main.dat`: `mapNN_MM_height.bin.lz` | container decoded (u8 W, u8 H, W*H blocks of 768 bytes); **block contents unknown** |
| dialogue | `msd*.dat`: `X_mapNN_MM.msd.lz`, X = A..E (one per character), 5 languages | decoded |
| event script | `hich.dat`: `X_mapNN_MM.script` (+ tiny `.hich`), X = A..E | container decoded; **commands only partly understood** |

## Item spawns and loading zones: NOT FOUND
No separate file for them exists under any map name. They are most likely driven by the per-map scripts (spawning and warping would be
script commands) and/or by data inside the height file, but that is a guess. Editing them needs the 188 game-specific script commands
decoded (see VM_SPEC.md) - or experiments:

## Experiments that need no code reading (use an emulator)
1. Collision: `height-fill` one block with 0x00, then 0xFF (and a few other values), patch with `rom-patch`, walk over that spot.
   Wall? Hole? Slope? Different terrain sound? That reveals what the 768 bytes mean. Use `height-diff` to confirm only that block changed.
   Block order is assumed row-major (index = y*W + x); the experiment also tells you whether that is right.
2. Spawns/zones: take a tiny script (e.g. `E_map13_09.script`, 60 bytes) and change one byte at a time, patch, and observe.
   Per-character scripts for the same map differ a lot in size (A_map13_09: 688 bytes, others ~68), so the A script is the richest one to study.
