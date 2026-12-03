# TETRA32 Memory Model

TETRA32 v0.1 has one flat, byte-addressable 32-bit address space shared by instructions and data. Its addresses range from `0x00000000` to `0xFFFFFFFF`, covering 4 GiB. The implemented memory map determines which addresses are backed by memory.

## Byte order and alignment

Instruction fetch and multi-byte data accesses are little-endian. A word store of `0x12345678` at `0x1000` puts `78 56 34 12` at `0x1000` through `0x1003`, in ascending address order.

| Access | Bytes transferred | Required alignment |

| Byte load/store     | 1 | Any address   |
| Halfword load/store | 2 | Multiple of 2 |
| Word load/store     | 4 | Multiple of 4 |
| Instruction fetch   | 4 | Multiple of 4 |

Narrow loads zero-extend. Narrow stores write the low bits of their source register and leave neighboring bytes alone.

## Address calculation and ordering

A load or store adds a sign-extended 18-bit byte displacement to its base register and keeps the low 32 bits. The same displacement counts bytes for every access size. For example, with `R2 = 0x1000`, `[R2 + 2]` addresses `0x1002`. It is aligned for a halfword and misaligned for a word.

v0.1 defines one core. Completed memory accesses take effect in program order. Instruction fetch sees earlier stores to the same mapped bytes.

## Memory faults

Check alignment first, then check that every byte of the access is mapped. Both checks complete before a load writes its destination or a store changes memory. A fault preserves registers, flags, memory, and the faulting PC. The host receives the fault reason, PC, and attempted address. An aligned control-flow target is checked for mapping by the next instruction fetch.

## Reference emulator map

The C++ reference emulator provides 64 KiB of executable RAM at `0x00000000` through `0x0000FFFF` inclusive. The first unmapped address is `0x00010000`. A fresh emulator starts with zero-filled RAM. CPU reset preserves that RAM so a loaded program can run again.

Interrupts, software fault handlers, and memory-mapped I/O are outside the v0.1 scope. See [ISA](ISA.md) for the rest of the fault behavior and how to run the reference tests.
