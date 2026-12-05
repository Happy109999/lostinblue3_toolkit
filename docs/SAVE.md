# Save data - what is known (from the game's save routine, NOT yet checked against a real .sav file)

Source: `FUN_020b582c` (live state -> save buffer) and its mirror `FUN_020b61d4` (save buffer -> live state) in the
ARM9 binary. Nothing here has been tested against an actual save; byte counts of the copy loops are inferred from the
loop counters and element types, so treat them as approximate until confirmed with real saves.

## Structure
* The game keeps **two save buffers** and picks one (a flag at +0x14 of the save-manager object selects A or B) - the usual
  A/B scheme for surviving power loss. Which one is newest is probably decided by a counter or checksum; not found yet.
* A save **record = 0x20-byte header + the live game state, at the same offsets + 0x20**
  (record offset = state offset + 0x20; every field copy I saw has that delta).
* The live state lives behind the global pointer at 0x0210CC20.

## State chunks copied in bulk (state offset : bytes)  - approximate
| state offset | bytes | note |
|---|---|---|
| 0x004..0x02A | small fields | header-ish values (several u16 / bytes) |
| 0x02A | 2 | **the per-playthrough seed** (low 10 bits drive door codes and an 8-entry shuffle) |
| 0x030 | 160 | |
| 0x0D0 | 120 | |
| 0x148 | 160 | |
| 0x1E8 | 120 | |
| 0x260 | 640 | largest single block |
| 0x4E0 | 160 | |
| 0x580 | 18, then 0x5BC: 100, 0x684: 60, 0x6FC: 40, 0x74C: 40, 0x79C: 211 | byte arrays |
| 0x944 | 68 | |
| 0x98A / 0x9B2 / 0x9DA | 20 each | |
| 0xA0E / 0xA22 | 4 / 12 | |
Also saved: three groups of **1000 flags** (groups 0, 1, 2 - the same flag arrays the script VM uses; this is the
story/progress state), and two more subsystems through `FUN_02073710` and `FUN_0207390c` (not read; unknown contents -
inventory and world objects are plausible candidates but this is a guess).

## NOT known
* Which chunk is the inventory, which fields hold the current map and position, what the item IDs are.
* The layout of the .sav file itself (slot count, where the two buffers sit, the 0x20-byte header, any checksum).
* Whether the game rejects a save whose checksum is wrong (almost certainly yes if one exists).

## How to find them quickly (needs real saves; ideally exported from melonDS/DeSmuME)
1. Save A: new game, first possible save.   2. Save B: same, after picking up exactly one item.
3. Save C: after the tutorial, standing at the quarry.   Diffing A/B shows the inventory bytes; diffing A/C shows the
location fields and the story flags that "skip the tutorial" - these can then be copied from C into A.

## Update: inventory containers and mushroom effects (from FUN_0208a8c4, the item-manager initialiser)
The bulk chunks above are **12 item containers**, 8 bytes per entry, state offsets / capacities:
0x030:20  0x0D0:15  0x148:20  0x1E8:15  0x260:20  0x300:20  0x3A0:20  0x440:20  0x4E0:5  0x508:5  0x530:5  0x558:5
(the first capacity is 10 instead of 20 when FUN_020665c8 returns non-zero). Inside an 8-byte entry, byte +4 holds
flags (low 7 bits), byte +5 a variant/effect byte, and the 16-bit at +6 a 9-bit count. What each container *is*
(per-character bag? equipment? storage?) and the item-ID field are not confirmed.

**Mushrooms:** there are 8 mushroom items (IDs 10000-10007: Black, Blue, Brown, Orange, Purple, Red, White, Yellow) and an
8-entry effect table at item-manager+0xCB1, rebuilt on every load (it is NOT stored in the save):
    table = [0, 1, 128, 2, 4, 8, 16, 32]
    srand(seed10)                         # seed10 = (u16 at state+0x2A) & 0x3FF - the same seed as the door codes
    repeat 50 times: a = rand15() % 8; b = rand15() % 8; swap(table[a], table[b])     # rand15 as in the door-code docs
FUN_0208bbe0 stores table[mushroom_index] into the item's variant byte (+5); the cooking overlay (overlay 12) turns
such values into an effect bitmask. Confirmed: the mechanism and its use of the save seed. NOT confirmed: that index = item ID - 10000,
and which value means which effect (poison, stomach, throat, heal...).

## The sample save (lib3tester2.sav, 8192 bytes)
Text markers: `cd1000intrpt` @0xDD0, three `L3AI` @0x1A1C/0x1A9C/0x1B1C (0x80 apart), `cd1000system` @0x1F40,
`LOSTinBLUE3:Card initialized001` @0x1FE0. Populated regions: 0xDD0-0x15CA, 0x1733-0x1B9C, 0x1C19-0x1FFE; the first 0xDD0 bytes are zero.
How these map onto the A/B records described above is not worked out yet.
