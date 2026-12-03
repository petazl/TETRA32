#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace tetra32 {

using Word = std::uint32_t;

enum class Stop {
    running, halted, alignment_fault, unmapped_address, illegal_instruction,
    divide_by_zero, divide_overflow
};

struct Status {
    Stop reason = Stop::running;
    std::optional<Word> address;
};

enum Opcode : Word {
    ADD = 0x01, SUB = 0x02, ADDI = 0x03, MUL = 0x04, DIV = 0x05, DIVU = 0x06,
    AND = 0x08, OR = 0x09, XOR = 0x0A, LSL = 0x0B, LSR = 0x0C, ASR = 0x0D,
    LUI = 0x10, ORI = 0x11,
    LDB = 0x18, LDH = 0x19, LDW = 0x1A, STB = 0x1B, STH = 0x1C, STW = 0x1D,
    CMP = 0x20, BEQ = 0x21, BNE = 0x22, BLT = 0x23, BGE = 0x24,
    BLTU = 0x25, BGEU = 0x26, CALL = 0x28, JMP = 0x29, HALT = 0x3F
};

class Machine {
public:
    // Host-accessible RAM for loading programs and inspecting their results.
    // Fresh RAM is zeroed. CPU reset preserves its contents.
    std::array<std::uint8_t, 65536> ram{};

    void reset() {
        regs_.fill(0);
        pc_ = 0;
        psr_ = 0;
        status_ = {};
    }

    Word pc() const { return pc_; }
    Word psr() const { return psr_; }
    Word reg(std::size_t index) const { return index == 0 ? 0 : regs_.at(index); }
    Status status() const { return status_; }

    void step() {
        if (status_.reason != Stop::running || !check_access(pc_, 4)) return;

        const Word instruction = read_bytes(pc_, 4);
        const Word opcode = instruction >> 26;
        const auto mask = operand_mask(opcode);
        if (!mask || (instruction & (0x03FFFFFFu & ~*mask))) {
            stop(Stop::illegal_instruction);
            return;
        }

        const Word rd = (instruction >> 22) & 15;
        const Word ra = (instruction >> 18) & 15;
        const Word rb = (instruction >> 14) & 15;
        const Word a = reg(ra);
        const Word b = reg(rb);
        const Word imm18 = static_cast<Word>(sign_extend(instruction, 18));
        const Word imm16 = instruction & 0xFFFFu;
        const Word count = b & 31;
        Word next_pc = pc_ + 4;

        switch (opcode) {
        case ADD: write_reg(rd, a + b); break;
        case SUB: write_reg(rd, a - b); break;
        case ADDI: write_reg(rd, a + imm18); break;
        case MUL: write_reg(rd, a * b); break;
        case DIV:
        case DIVU:
            if (b == 0) {
                stop(Stop::divide_by_zero);
                return;
            }
            if (opcode == DIV) {
                if (a == 0x80000000u && b == 0xFFFFFFFFu) {
                    stop(Stop::divide_overflow);
                    return;
                }
                write_reg(rd, static_cast<Word>(sign_extend(a, 32) / sign_extend(b, 32)));
            } else {
                write_reg(rd, a / b);
            }
            break;
        case AND: write_reg(rd, a & b); break;
        case OR: write_reg(rd, a | b); break;
        case XOR: write_reg(rd, a ^ b); break;
        case LSL: write_reg(rd, a << count); break;
        case LSR: write_reg(rd, a >> count); break;
        case ASR: write_reg(rd, (a & 0x80000000u) ? ~(~a >> count) : (a >> count)); break;
        case LUI: write_reg(rd, imm16 << 16); break;
        case ORI: write_reg(rd, a | imm16); break;
        case LDB: case LDH: case LDW: {
            const Word address = a + imm18;
            const Word size = 1u << (opcode - LDB);
            if (!check_access(address, size)) return;
            write_reg(rd, read_bytes(address, size));
            break;
        }
        case STB: case STH: case STW: {
            const Word address = a + imm18;
            const Word size = 1u << (opcode - STB);
            if (!check_access(address, size)) return;
            write_bytes(address, size, reg(rd));
            break;
        }
        case CMP: {
            const Word result = a - b;
            const auto exact = sign_extend(a, 32) - sign_extend(b, 32);
            const bool overflow = exact < -2147483648LL || exact > 2147483647LL;
            psr_ = (result == 0 ? z : 0) | ((result >> 31) ? n : 0)
                 | (a < b ? c : 0) | (overflow ? v : 0);
            break;
        }
        case BEQ: case BNE: case BLT: case BGE: case BLTU: case BGEU:
            if (branch_taken(opcode)) next_pc = relative_target(instruction);
            break;
        case CALL:
            write_reg(rd, next_pc);
            next_pc = relative_target(instruction);
            break;
        case JMP:
            if ((a & 3u) != 0) {
                stop(Stop::alignment_fault, a);
                return;
            }
            next_pc = a;
            break;
        case HALT:
            stop(Stop::halted);
            return;
        }
        pc_ = next_pc;
    }

private:
    static constexpr Word z = 1, n = 2, c = 4, v = 8;
    std::array<Word, 16> regs_{};
    Word pc_ = 0;
    Word psr_ = 0;
    Status status_{};

    static std::optional<Word> operand_mask(Word opcode) {
        switch (opcode) {
        case ADD: case SUB: case MUL: case DIV: case DIVU: case AND: case OR:
        case XOR: case LSL: case LSR: case ASR: return 0x03FFC000u;
        case ADDI: case LDB: case LDH: case LDW: case STB: case STH: case STW:
        case CALL: return 0x03FFFFFFu;
        case LUI: return 0x03C0FFFFu;
        case ORI: return 0x03FCFFFFu;
        case CMP: return 0x003FC000u;
        case BEQ: case BNE: case BLT: case BGE: case BLTU: case BGEU: return 0x003FFFFFu;
        case JMP: return 0x003C0000u;
        case HALT: return 0u;
        default: return std::nullopt;
        }
    }

    static std::int64_t sign_extend(Word bits, unsigned width) {
        const auto modulus = std::int64_t{1} << width;
        const auto value = static_cast<std::int64_t>(bits) & (modulus - 1);
        return value >= modulus / 2 ? value - modulus : value;
    }

    Word relative_target(Word instruction) const {
        return pc_ + static_cast<Word>(4 * sign_extend(instruction, 22));
    }

    bool branch_taken(Word opcode) const {
        const bool signed_less = bool(psr_ & n) != bool(psr_ & v);
        switch (opcode) {
        case BEQ: return (psr_ & z) != 0;
        case BNE: return (psr_ & z) == 0;
        case BLT: return signed_less;
        case BGE: return !signed_less;
        case BLTU: return (psr_ & c) != 0;
        case BGEU: return (psr_ & c) == 0;
        default: return false;
        }
    }

    void write_reg(Word index, Word value) {
        if (index != 0) regs_[index] = value;
    }

    void stop(Stop reason, std::optional<Word> address = std::nullopt) {
        status_ = {reason, address};
    }

    bool check_access(Word address, Word size) {
        if ((address & (size - 1)) != 0) {
            stop(Stop::alignment_fault, address);
            return false;
        }
        if (address > ram.size() - size) {
            stop(Stop::unmapped_address, address);
            return false;
        }
        return true;
    }

    Word read_bytes(Word address, Word size) const {
        Word value = 0;
        for (Word i = 0; i < size; ++i) value |= Word(ram[address + i]) << (8 * i);
        return value;
    }

    void write_bytes(Word address, Word size, Word value) {
        for (Word i = 0; i < size; ++i) ram[address + i] = static_cast<std::uint8_t>(value >> (8 * i));
    }
};

} // namespace tetra32
