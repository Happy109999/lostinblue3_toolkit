# Script files (hich.dat: `X_mapNN_MM.script`, X = A..E) - decode / re-encode, and what is known

## Tool
    ./lib3 script-dump  A_map00_01.script out.txt      # text: header, prelude, one block per function
    ./lib3 script-build out.txt new.script             # operands may be edited; function sizes must not change
    ./lib3 script-build out.txt new.script --allow-resize   # jump targets are absolute file offsets and are NOT adjusted
Tested: 198 of 198 MHCS scripts rebuild byte-identically (`ev_10_00.script` is a different, non-MHCS file); an operand edit
(SLEEP 99) survived rebuild + re-dump; a size-changing edit is refused. 745 of 850 functions (88%) decode to instructions;
the rest (and the "prelude" before the first function, which holds code or data that is not in the function table) are kept as
raw hex lines, so nothing is lost. Command layouts live in `include/lib3_script.hpp`.

## How the layouts were found
The 188 game-specific command handlers are not in the Ghidra export, so their code was run in a small ARM interpreter against the real
script bytes with the four operand-reader functions hooked. The emulator reproduced all 29 known built-in layouts exactly. Handlers whose
operand reads depend on game state were then repaired from the data (each function must tile exactly to its known end; strict, no stray zeros).
Opcode 150, for example, turned out to be `w` (it only reads its operand when its wait condition is met).

## What the commands appear to be (evidence in brackets; names are NOT assigned unless certain)
* Dialogue: 127 (`dd`), 42 (`dd`), 140, 44, 204, 129 carry 7-digit message IDs (the 1xxxxxx numbers in the .msd text).
* Loading an actor/model by name: 157 (`bss`: "c001".."c005", "o402_mdl_001"). 160 (`bs`): event animation names ("e02_c001_01").
  171 (`s`): cutscene/event ids ("ev_02a", "ev_09a"). 176 (`ds`): "e09_01", "e05_00".
* 150 (`w`): waits (jumps back to itself and sleeps a frame) until a game flag is ready.
* 103 (`wwdddwdd`, 60 uses in 30 scripts): looks like a **placement/spawn** command: two fields are 20.12 fixed-point coordinates
  (61440 = 15.0; negative values like 4294885376 = -20.0), one is an angle (0, 30, 90, 180, 270, 315). UNCONFIRMED.
* Commands whose handlers can reach the item-manager code: 48 (`d`, value 0 or 1, 737 uses), 95/96 (`dwb`), 103, 105, 206, 208.
  Mushroom item ids (10000-10007) never appear as literal operands.

## Loading zones and item placement: still NOT found
* **Loading zones:** the map loader is `FUN_0205e048` (the only user of the `map%02d_%02d` file name format; called from 0x0205E7D4 and 0x02062B20).
  No script command handler reaches it within 5 call levels, so zones are not triggered by script commands. They are probably map data
  (my guess: the collision grid) read by the map manager.
* **Items:** no script operand holds an item id. Command 103 and the item-manager commands are candidates, but I have not confirmed any.
Next steps that need no code reading: the collision-block experiment (`height-fill`) for zones, and changing X/Z/angle of one op_103 for spawns.
