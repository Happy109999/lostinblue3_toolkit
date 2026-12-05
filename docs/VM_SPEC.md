# Script virtual machine (recovered from the ARM9 code)  -- partially verified

Source files named by the game's own assertions: `script_data.cpp`, `script_engine.cpp`,
`standard_commands.cpp`, `logic.cpp`, `logic_context.cpp`, `logic_manager.cpp`, `man_no_manager.cpp`.
They sit contiguously at 0x0208FA90..0x0209244C in the ARM9 binary.

## What is solid (read directly from decompiled code)
* **Main loop** (`FUN_02091888`): save pc, fetch u16 opcode, call `handler[opcode](ctx)`, repeat until the
  context's status word becomes non-zero. On exit the (base, pc) pair is stored back, so a *yield*
  that leaves `saved pc` at the start of the instruction re-executes that instruction next frame (that is how WAIT works).
* **Operand readers**: `FUN_02091768` = u16 (little endian), `FUN_02091750` = u32, `FUN_02091780` = u8,
  `FUN_02091710` = NUL-terminated string. All read from `code_base + pc` and advance pc.
* **Call stack**: 8 deep, holds (code_base, pc). `CALL mode, id`: push; if `mode == 2` switch to the alternate
  code segment (`ctx[1]`); pc = lookup(id) in a sorted `{key, offset}` table (binary search, `FUN_020915a8`).
  `JUMP` takes a raw offset instead.
* **Flags**: byte array `flags[group * 1000 + index]`; group 10 is aliased to group 2.
* **Variables**: 32-bit ints `vars[group * 3 + index]`.
* **Dispatch table**: 222 handler pointers at 0x020D3D2C. Opcodes 0-4 are the error handler,
  5-33 are the built-ins below, 34-221 (188 of them) are game-specific commands implemented in overlay 34.

## Built-in opcodes (5-33)   operands: w=u16 d=u32
| op | name | operands | meaning |
|---|---|---|---|
| 5 | END | | end / return from top level |
| 6,7 | END_IF_FLAG / END_IF_NOT_FLAG | w w | flag(group,idx) |
| 8 | SLEEP | w | wait n frames (n=0 is an assertion failure) |
| 9,10 | WAIT_FLAG_SET / WAIT_FLAG_CLEAR | w w | block until flag is set / clear |
| 11 | JUMP | d | pc = offset |
| 12,13 | JUMP_IF_FLAG / JUMP_IF_NOT_FLAG | w w d | |
| 14 | CALL | d d | mode, function id |
| 15,16 | CALL_IF_FLAG / CALL_IF_NOT_FLAG | w w d d | |
| 17 | RETURN | | pop call stack |
| 18,19 | RETURN_IF_FLAG / RETURN_IF_NOT_FLAG | w w | |
| 20,21,22 | FLAG_SET / FLAG_CLEAR / FLAG_TOGGLE | w w | |
| 23 | VAR_SET | w w d | var = imm |
| 24,25 | VAR_INC / VAR_DEC | w w | |
| 26,27,28 | VAR_ADD / VAR_MUL / VAR_DIV | w w d | signed 32-bit; DIV uses the ARM EABI divide helper |
| 29 | JUMP_IF_VAR | w w d d d | v=var; args (mode, other, target); mode 0:other<v 1:other<=v 2:v<other 3:v<=other 4:== 5:!= ; others assert |
| 30,31 | CAST_OP_30 / CAST_OP_31 | w | operate on a "cast" (character/actor) number via the logic manager; value>>14 must be 0 |
| 32,33 | CAST_JUMP_IF / CAST_JUMP_IFNOT | w d | jump to offset depending on a cast query (semantics of the query not identified) |

## Script files (found since the first version of this document)
* Scripts live in **`hich.dat`**: 199 `*.script` files (480 KB) + 198 small `*.hich` files, one pair per scene/map
  (`A_after`, `A_common`, `A_map00_01`, ...).
* `.script` header (validated by `FUN_02091524`): `'MHCS'`, u16 1, u16 1, u32 offset-of-function-table (at +8),
  then code. Function table: `u32 count`, then `count * { u32 key, u32 offset }` sorted by key. Keys look like
  32-bit hashes of function names (the names are not stored). Offsets are from the start of the file.
* Instruction stream = u16 opcode + operands. Of 850 functions, **53 decode exactly** using the built-in operand
  layouts and the heuristic custom layouts; the very common built-ins (SLEEP 1203x, CALL 263x, JUMP_IF_FLAG 151x,
  FLAG_SET 85x) decode cleanly, which supports the model. Everything else breaks at a game-specific opcode.
* An automatic solver that infers operand lengths from the scripts (each function must tile exactly to its end)
  recovered plausible lengths for ~90 opcodes but gave implausible ones (60+ bytes) when its search cap was raised,
  so **those results were not trusted or shipped**.
* `.hich` files start with the word `logic`; probably a per-script header/section list (not decoded).
* Fix: run `ghidra/define_script_handlers.py` and re-export; the real operand reads will then be in the C.

## What is NOT verified
* Custom-opcode operand layouts (see above).
* Operand layouts for custom opcodes 34-221 are heuristic (`include/lib3_vm_opcodes.h`).
* The semantics (what each of the 188 custom commands *does*) are unknown - only sizes are being recovered.
