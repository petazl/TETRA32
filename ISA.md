# TETRA32 Instruction Set Architecture

Version *0.1*. TETRA32 is a 32-bit, RISC-inspired load/store ISA with fixed 32-bit instruction words.

- [Opcode list](ISA.yaml) lists each machine instruction, its numeric opcode, and its operation.
- [Programmer’s model](PROGRAMMERS_MODEL.md) defines the registers, PC, flags, and reset state.
- [Memory model](MEMORY_MODEL.md) defines addresses, byte order, access sizes, alignment, and the emulator memory map.

## Conventions

`rd` is a destination register, `ra` and `rb` are source registers, and `rs` is the source register for a store or register jump. `base` is the register holding the base address. Assembly writes the destination first when there is one.

`u32(x)` keeps the low 32 bits of `x` (arithmetic modulo 2³²). `s32(x)` interprets a 32-bit pattern as two’s complement. `sext(x, 32)` copies the sign bit into the new upper bits. `zext(x, 32)` fills the upper bits with zeros. A range such as `[31:26]` includes both endpoints.

An instruction reads operands from the state before it executes. Its changes commit on success. The default next PC is `u32(PC + 4)`. Flags are preserved unless the operation explicitly updates them.

## Encoding

Every instruction has a 6-bit opcode in bits `31:26`. Each register number occupies 4 bits. The formats below show the fields after the opcode. Every omitted bit must be zero. A nonzero unused bit or an unassigned opcode raises an illegal-instruction fault. Instruction words are stored little-endian.

| Format | Operand fields |

| `RRR`   | `rd [25:22]`, `ra [21:18]`, `rb [17:14]` |
| `RRI18` | `rd [25:22]`, `ra [21:18]`, `imm18 [17:0]` |
| `LOAD`  | `rd [25:22]`, `base [21:18]`, `imm18 [17:0]` |
| `STORE` | `rs [25:22]`, `base [21:18]`, `imm18 [17:0]` |
| `RRI16` | `rd [25:22]`, `ra [21:18]`, `imm16 [15:0]` |
| `RI16`  | `rd [25:22]`, `imm16 [15:0]` |
| `CMP`   | `ra [21:18]`, `rb [17:14]` |
| `BR`    | `disp22 [21:0]` |
| `CALL`  | `rd [25:22]`, `disp22 [21:0]` |
| `JMP`   | `rs [21:18]` |
| `NONE`  | None |

| Field | Meaning | Range |

| `imm18` | Signed immediate. For memory operations, a displacement in bytes. | −131,072 to 131,071 |
| `imm16` | Unsigned immediate for `LUI` and `ORI`. | 0 to 65,535 |
| `disp22` | Signed displacement in 4-byte instruction units. | −2,097,152 to 2,097,151 |

For example, `ADDI R1, R0, 3` encodes as `0x0C400003`. In memory its bytes are `03 00 40 0C`.

## Instruction reference

| Syntax | Opcode | Format | Operation |

### Integer arithmetic

| `ADD rd, ra, rb`   | `0x01` | `RRR`   | R[rd] = u32(R[ra] + R[rb]) |
| `SUB rd, ra, rb`   | `0x02` | `RRR`   | R[rd] = u32(R[ra] - R[rb]) |
| `ADDI rd, ra, imm` | `0x03` | `RRI18` | R[rd] = u32(R[ra] + sext(imm18, 32)) |
| `MUL rd, ra, rb`   | `0x04` | `RRR`   | R[rd] = u32(the full product of R[ra] and R[rb]) |
| `DIV rd, ra, rb`   | `0x05` | `RRR`   | R[rd] = u32(s32(R[ra]) / s32(R[rb])), with quotient rounded toward zero. |
| `DIVU rd, ra, rb`  | `0x06` | `RRR`   | R[rd] = unsigned quotient of R[ra] / R[rb], rounded down. |

### Logic, shifts, and constants

| `AND rd, ra, rb`  | `0x08` | `RRR`   | R[rd] = bitwise AND of R[ra] and R[rb] |
| `OR rd, ra, rb`   | `0x09` | `RRR`   | R[rd] = bitwise OR of R[ra] and R[rb] |
| `XOR rd, ra, rb`  | `0x0A` | `RRR`   | R[rd] = bitwise XOR of R[ra] and R[rb] |
| `LSL rd, ra, rb`  | `0x0B` | `RRR`   | Shift R[ra] left by R[rb][4:0], fill with zeros, and write low 32 bits to R[rd]. |
| `LSR rd, ra, rb`  | `0x0C` | `RRR`   | Shift R[ra] right by R[rb][4:0], fill with zeros, and write to R[rd]. |
| `ASR rd, ra, rb`  | `0x0D` | `RRR`   | Shift R[ra] right by R[rb][4:0], fill with copies of bit 31, and write to R[rd]. |
| `LUI rd, imm`     | `0x10` | `RI16`  | R[rd] = imm16 shifted left 16 bits; low half is zero. |
| `ORI rd, ra, imm` | `0x11` | `RRI16` | R[rd] = bitwise OR of R[ra] and zext(imm16, 32). |

### Loads and stores

| `LDB rd, [base + offset]` | `0x18` | `LOAD`  | Read 1 byte at the effective address, zero-extend to 32 bits, and write to R[rd]. |
| `LDH rd, [base + offset]` | `0x19` | `LOAD`  | Read 2 bytes little-endian, zero-extend to 32 bits, and write to R[rd]. |
| `LDW rd, [base + offset]` | `0x1A` | `LOAD`  | Read 4 bytes little-endian and write to R[rd]. |
| `STB rs, [base + offset]` | `0x1B` | `STORE` | Store R[rs][7:0] at the effective address. |
| `STH rs, [base + offset]` | `0x1C` | `STORE` | Store R[rs][15:0] as 2 little-endian bytes. |
| `STW rs, [base + offset]` | `0x1D` | `STORE` | Store R[rs] as 4 little-endian bytes. |

### Compare and branch

| `CMP ra, rb`  | `0x20`  | `CMP` | Compute t = u32(R[ra] - R[rb]) and update flags. GPR values are preserved. |
| `BEQ target`  | `0x21`  | `BR`  | Use relative target if Z = 1. |
| `BNE target`  | `0x22`  | `BR`  | Use relative target if Z = 0. |
| `BLT target`  | `0x23`  | `BR`  | Use relative target if N differs from V. |
| `BGE target`  | `0x24`  | `BR`  | Use relative target if N equals V. |
| `BLTU target` | `0x25`  | `BR`  | Use relative target if C = 1. |
| `BGEU target` | `0x26`  | `BR`  | Use relative target if C = 0. |

### Calls, jumps, and halt

| `CALL rd, target` | `0x28` | `CALL` | R[rd] = u32(PC + 4), then set PC to the relative target computed from the original PC. |
| `JMP rs`          | `0x29` | `JMP`  | Set PC to the register target after checking its alignment. |
| `HALT`            | `0x3F` | `NONE` | Enter the normal stopped state and leave PC and all data state as they are. |

### Examples

Use `LUI` and `ORI` to build a full 32-bit constant. `LUI` sets the upper half and clears the lower half. `ORI` inserts the lower half here because those bits start at zero.

```asm
LUI R1, 0x1234
ORI R1, R1, 0x5678
```

`R1` now holds `0x12345678`. Signed `DIV` and unsigned `DIVU` interpret that same register format differently. For example, with the operands `0xFFFFFFFF` and `2`, `DIV` produces zero and `DIVU` produces `0x7FFFFFFF`.

## Control flow and assembler aliases

Conditional branches and `CALL` use `u32(PC + 4 × sext(disp22, 32))`. The base is the address of the branch or call itself. An untaken conditional branch continues at `PC + 4`. For example, an offset of `+3` at `0x1000` targets `0x100C`.

`CALL` writes the address of the following instruction to the named link register and transfers control. `JMP` takes an exact byte address from its source register. A misaligned target faults at the jump and preserves the PC. An aligned target commits, and the next fetch checks whether it is mapped.

| Alias | Encoded as | Purpose |

| `B target` | `CALL R0, target` | Unconditional PC-relative branch. `R0` discards the return address. |
| `RTN rs`   | `JMP rs`          | Return through the register holding the saved address. |

## Stops and faults

`HALT` stops normally with the PC at the `HALT` instruction. A fault stops with a reason and the faulting PC. Alignment and mapping faults also report the attempted byte address. A fault leaves the PC, registers, flags, and memory unchanged by the faulting instruction. Reset clears the stopped state.

| Fault | Trigger |

| `alignment_fault`     | A misaligned fetch, load, store, or register jump. |
| `unmapped_address`    | A fetch, load, or store touches an unmapped byte. |
| `illegal_instruction` | An unassigned opcode or a nonzero unused bit. |
| `divide_by_zero`      | A zero divisor in `DIV` or `DIVU`. |
| `divide_overflow`     | `DIV` tries to divide −2³¹ by −1. |

Check fetch alignment and mapping before decoding. Reject invalid encodings before executing them. For each memory access, check alignment before mapping.

## Reference emulator

[`tetra32.hpp`](tetra32.hpp) provides the C++17 functional reference model. The host loads machine-code bytes into `Machine::ram`, calls `step()` to execute one instruction, and can inspect the PC, registers, flags, RAM, and stop status. The model describes architecturally visible results without simulating clock cycles. [`tetra32_tests.cpp`](tetra32_tests.cpp) contains six test groups, including a countdown function that branches, stores a result, and returns through its link register.

Build and run the tests from the TETRA32 folder in PowerShell with GCC:

```powershell
g++ -std=c++17 -Wall -Wextra -Wpedantic -Werror tetra32_tests.cpp -o tetra32_tests.exe
if ($LASTEXITCODE -eq 0) { .\tetra32_tests.exe }
```
