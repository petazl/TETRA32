#include "tetra32.hpp"

#include <cstdlib>
#include <iostream>
#include <string_view>

using namespace tetra32;

void expect(bool condition, std::string_view description) {
    if (condition) return;
    std::cerr << "FAIL: " << description << '\n';
    std::exit(1);
}

constexpr Word op(Opcode opcode) { return Word(opcode) << 26; }
constexpr Word rrr(Opcode opcode, Word rd, Word ra, Word rb) {
    return op(opcode) | (rd << 22) | (ra << 18) | (rb << 14);
}
constexpr Word imm(Opcode opcode, Word rd, Word ra, int value) {
    return rrr(opcode, rd, ra, 0) | (Word(value) & 0x3FFFFu);
}
constexpr Word rel(Opcode opcode, Word rd, int words) {
    return op(opcode) | (rd << 22) | (Word(words) & 0x3FFFFFu);
}

void put(Machine& cpu, Word address, Word word) {
    for (Word i = 0; i < 4; ++i) cpu.ram.at(address + i) = std::uint8_t(word >> (8 * i));
}

void run(Machine& cpu, unsigned limit = 100) {
    while (cpu.status().reason == Stop::running && limit > 0) {
        cpu.step();
        --limit;
    }
    expect(cpu.status().reason != Stop::running, "program reaches a stop within the test limit");
}

void countdown() {
    Machine cpu;
    // A hand-encoded ADDI R1, R0, 3, followed by CALL R15 and a countdown function.
    put(cpu, 0, 0x0C400003);
    put(cpu, 4, rel(CALL, 15, 3));
    put(cpu, 8, op(HALT));
    put(cpu, 16, imm(ADDI, 1, 1, -1));
    put(cpu, 20, imm(ADDI, 2, 2, 1));
    put(cpu, 24, rrr(CMP, 0, 1, 0));
    put(cpu, 28, rel(BNE, 0, -3));
    put(cpu, 32, imm(STW, 2, 0, 0x100));
    put(cpu, 36, rrr(JMP, 0, 15, 0)); // RTN R15
    run(cpu);
    expect(cpu.status().reason == Stop::halted && cpu.pc() == 8, "return lands on HALT");
    expect(cpu.reg(1) == 0 && cpu.reg(2) == 3 && cpu.reg(15) == 8, "countdown and link register");
    expect(cpu.ram[0x100] == 3 && cpu.psr() == 1, "word store preserves the equality flag");
    cpu.reset();
    expect(cpu.status().reason == Stop::running && cpu.pc() == 0, "reset resumes a halted CPU");
    expect(cpu.reg(1) == 0 && cpu.reg(2) == 0 && cpu.reg(15) == 0 && cpu.psr() == 0, "reset clears registers and flags");
    expect(cpu.ram[0x100] == 3, "CPU reset preserves RAM");
}

void memory_widths() {
    Machine cpu;
    put(cpu, 0, imm(LUI, 1, 0, 0x1234));
    put(cpu, 4, imm(ORI, 1, 1, 0xFEDC));
    put(cpu, 8, imm(STW, 1, 0, 0x100));
    put(cpu, 12, imm(LDW, 2, 0, 0x100));
    put(cpu, 16, imm(STH, 1, 0, 0x102));
    put(cpu, 20, imm(LDH, 3, 0, 0x102));
    put(cpu, 24, imm(STB, 1, 0, 0x101));
    put(cpu, 28, imm(LDB, 4, 0, 0x101));
    put(cpu, 32, imm(ADDI, 0, 0, 42));
    put(cpu, 36, op(HALT));
    run(cpu);
    expect(cpu.reg(2) == 0x1234FEDCu, "full word round trip");
    expect(cpu.reg(3) == 0xFEDCu && cpu.reg(4) == 0xDCu, "narrow loads zero-extend");
    expect(cpu.ram[0x100] == 0xDC && cpu.ram[0x101] == 0xDC && cpu.ram[0x102] == 0xDC && cpu.ram[0x103] == 0xFE,
           "little-endian narrow stores leave neighboring bytes alone");
    expect(cpu.reg(0) == 0, "writes to R0 are discarded");
}

void arithmetic() {
    Machine cpu;
    put(cpu, 0, imm(ADDI, 1, 0, -1));
    put(cpu, 4, imm(ADDI, 2, 0, 2));
    put(cpu, 8, imm(ADDI, 3, 0, 33));
    put(cpu, 12, rrr(CMP, 0, 0, 2));
    put(cpu, 16, rrr(ADD, 4, 1, 2));
    put(cpu, 20, rrr(SUB, 5, 0, 2));
    put(cpu, 24, rrr(MUL, 6, 1, 2));
    put(cpu, 28, rrr(DIV, 7, 5, 3));
    put(cpu, 32, rrr(DIVU, 8, 1, 2));
    put(cpu, 36, rrr(AND, 9, 1, 2));
    put(cpu, 40, rrr(OR, 10, 2, 3));
    put(cpu, 44, rrr(XOR, 11, 1, 1));
    put(cpu, 48, rrr(LSL, 12, 2, 3));
    put(cpu, 52, rrr(LSR, 13, 1, 3));
    put(cpu, 56, rrr(ASR, 14, 5, 3));
    put(cpu, 60, op(HALT));
    run(cpu);
    expect(cpu.reg(4) == 1 && cpu.reg(5) == 0xFFFFFFFEu && cpu.reg(6) == 0xFFFFFFFEu, "wrapping arithmetic");
    expect(cpu.reg(7) == 0 && cpu.reg(8) == 0x7FFFFFFFu, "signed and unsigned quotients");
    expect(cpu.reg(9) == 2 && cpu.reg(10) == 35 && cpu.reg(11) == 0, "bitwise operations");
    expect(cpu.reg(12) == 4 && cpu.reg(13) == 0x7FFFFFFFu && cpu.reg(14) == 0xFFFFFFFFu, "masked shift counts and fill rules");
    expect(cpu.psr() == 6, "arithmetic and logic preserve CMP flags");
}

void branches() {
    for (const Opcode branch : {BEQ, BNE, BLT, BGE, BLTU, BGEU}) {
        Machine cpu;
        put(cpu, 0, imm(LUI, 1, 0, 0x8000));
        put(cpu, 4, imm(ADDI, 2, 0, 1));
        put(cpu, 8, rrr(CMP, 0, 1, 2));
        put(cpu, 12, rel(branch, 0, 2));
        put(cpu, 16, op(HALT));
        put(cpu, 20, op(HALT));
        run(cpu);
        expect(cpu.psr() == 8, "CMP signed overflow with no unsigned borrow");
        const bool taken = branch == BNE || branch == BLT || branch == BGEU;
        expect(cpu.pc() == (taken ? 20u : 16u), "branch reads the correct condition");
    }
}

void faults() {
    Machine cpu;
    put(cpu, 0, imm(ADDI, 1, 0, 77));
    put(cpu, 4, rrr(CMP, 0, 0, 0));
    put(cpu, 8, imm(STW, 1, 0, 0x10001));
    run(cpu);
    expect(cpu.status().reason == Stop::alignment_fault && cpu.status().address == 0x10001,
           "alignment wins over mapping and reports the attempted address");
    expect(cpu.pc() == 8 && cpu.reg(1) == 77 && cpu.psr() == 1, "precise store fault");

    cpu.reset();
    put(cpu, 0, imm(LDW, 0, 0, 0x10000));
    run(cpu);
    expect(cpu.status().reason == Stop::unmapped_address && cpu.pc() == 0, "load into R0 can still fault");

    cpu.reset();
    put(cpu, 0, imm(ADDI, 1, 0, 3));
    put(cpu, 4, rrr(JMP, 0, 1, 0));
    run(cpu);
    expect(cpu.status().reason == Stop::alignment_fault && cpu.status().address == 3 && cpu.pc() == 4,
           "misaligned jump faults at the jump");

    cpu.reset();
    put(cpu, 0, rel(CALL, 0, 0x4000)); // B to the first unmapped address
    run(cpu);
    expect(cpu.status().reason == Stop::unmapped_address && cpu.pc() == 0x10000 && cpu.reg(0) == 0,
           "aligned branch commits before the unmapped fetch faults");

    for (Word invalid : {0u, op(HALT) | 1u, rrr(ADD, 1, 2, 3) | 1u, imm(LUI, 1, 1, 1)}) {
        cpu.reset();
        put(cpu, 0, invalid);
        run(cpu);
        expect(cpu.status().reason == Stop::illegal_instruction && cpu.pc() == 0, "invalid opcode or unused bits");
    }

    for (auto expected : {Stop::divide_by_zero, Stop::divide_overflow}) {
        cpu.reset();
        put(cpu, 0, imm(LUI, 1, 0, 0x8000));
        put(cpu, 4, imm(ADDI, 2, 0, expected == Stop::divide_by_zero ? 0 : -1));
        put(cpu, 8, imm(ADDI, 3, 0, 77));
        put(cpu, 12, rrr(CMP, 0, 0, 0));
        put(cpu, 16, rrr(DIV, 3, 1, 2));
        run(cpu);
        expect(cpu.status().reason == expected && cpu.pc() == 16 && cpu.reg(3) == 77 && cpu.psr() == 1,
               "precise division fault and correct fault reason");
    }
}

void address_wrap() {
    Machine cpu;
    put(cpu, 0, imm(ADDI, 1, 0, -4));
    put(cpu, 4, imm(LDW, 2, 1, 4));
    put(cpu, 8, op(HALT));
    run(cpu);
    expect(cpu.reg(2) == imm(ADDI, 1, 0, -4), "wrapped address reads the instruction bytes as data");
}

int main() {
    countdown();
    memory_widths();
    arithmetic();
    branches();
    faults();
    address_wrap();
    std::cout << "PASS: 6 TETRA32 test groups\n";
}
