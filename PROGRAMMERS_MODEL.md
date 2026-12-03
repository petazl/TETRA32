# TETRA32 Programmer’s Model

The programmer-visible state consists of the general-purpose registers, the program counter, the processor status register, and the contents of mapped memory.

## General-purpose registers

TETRA32 has 16 registers, `R0` through `R15`. Each holds 32 bits (4 bytes).

- `R0` always reads as zero. Writes to it are ignored. A load targeting `R0` still accesses memory and can fault.
- `R1` through `R15` are general-purpose registers. Reset clears them to zero. A call can use any register to hold its return address.
- A register holds a bit pattern. The instruction determines how to interpret it. For example, `0xFFFFFFFF` represents −1 in signed division and 4,294,967,295 in unsigned division.

## Program counter

The 32-bit `PC` holds the byte address of the current instruction. It is separate from the general-purpose registers. Reset sets it to `0x00000000`.

Instructions are 4 bytes long and require 4-byte alignment. After a successful instruction the PC advances by four, unless the instruction branches, jumps, calls, or halts. A fault leaves the PC at the faulting instruction. See [ISA](ISA.md) for control-flow rules and [Memory Model](MEMORY_MODEL.md) for access checks.

## Processor status register

The 32-bit `PSR` holds four condition flags. Reset clears all four. `CMP Ra, Rb` computes the low 32 bits of `Ra − Rb` and updates the flags without writing a general-purpose register. All other v0.1 instructions preserve these flags, apart from the reset action.

| Bit | Flag | Set by `CMP` when |

| 0    | `Z` (zero)     | The 32-bit difference is zero. |
| 1    | `N` (negative) | Bit 31 of the 32-bit difference is 1. |
| 2    | `C` (borrow)   | Unsigned `Ra < Rb`. A borrow occurred. |
| 3    | `V` (overflow) | The exact signed difference is outside −2³¹ through 2³¹−1. |
| 31–4 | Reserved       | Reserved in v0.1. |

Branches read the named flags. v0.1 has no instruction that directly reads or writes the PSR.

## Integer sizes

| Size | Bits | Bytes |

| Byte     | 8  | 1 |
| Halfword | 16 | 2 |
| Word     | 32 | 4 |

Byte and halfword loads zero-extend into a full register. Their stores take the low 8 or 16 bits of the source register. Word loads and stores transfer all 32 bits.
