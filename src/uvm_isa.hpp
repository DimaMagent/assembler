#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>

constexpr size_t kInstructionSize = 6;
constexpr size_t kRegisterCount = 32;
constexpr size_t kDataMemorySize = 131072; // 2^17 ячеек (адрес в read_mem занимает 17 бит)

using EncodedInstruction = std::array<uint8_t, kInstructionSize>;

struct Instruction {
    std::string mnemonic;
    uint32_t a = 0;
    uint64_t b = 0;
    uint64_t c = 0;
    bool has_b = false;
    bool has_c = false;
};

inline std::string mnemonic_from_opcode(uint32_t a) {
    switch (a) {
        case 6:
            return "load_const";
        case 119:
            return "read_mem";
        case 53:
            return "write_mem";
        case 49:
            return "popcnt";
        default:
            throw std::runtime_error("Неизвестный код операции A=" + std::to_string(a));
    }
}

inline Instruction decode_instruction(const EncodedInstruction& bytes) {
    uint64_t packed = 0;
    for (size_t i = 0; i < kInstructionSize; ++i) {
        packed |= static_cast<uint64_t>(bytes[i]) << (i * 8);
    }

    Instruction ins;
    ins.a = static_cast<uint32_t>(packed & 0x7FULL);
    ins.mnemonic = mnemonic_from_opcode(ins.a);
    ins.has_b = true;
    ins.has_c = true;

    switch (ins.a) {
        case 6:
            // A: биты 0-6, B: биты 7-35 (29 бит), C: биты 36-40 (5 бит)
            ins.b = (packed >> 7) & 0x1FFFFFFFULL;
            ins.c = (packed >> 36) & 0x1FULL;
            break;
        case 119:
            // A: биты 0-6, B: биты 7-11 (5 бит), C: биты 12-28 (17 бит)
            ins.b = (packed >> 7) & 0x1FULL;
            ins.c = (packed >> 12) & 0x1FFFFULL;
            break;
        case 53:
        case 49:
            // A: биты 0-6, B: биты 7-11 (5 бит), C: биты 12-16 (5 бит)
            ins.b = (packed >> 7) & 0x1FULL;
            ins.c = (packed >> 12) & 0x1FULL;
            break;
        default:
            throw std::runtime_error("Неподдерживаемый код операции при декодировании: " +
                                     std::to_string(ins.a));
    }

    return ins;
}