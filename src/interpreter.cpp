#include "uvm_isa.hpp"

#include <array>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

struct InterpreterArgs {
    std::string binary_path;
    std::string dump_path;
    size_t range_start = 0;
    size_t range_end = 0;
};

std::pair<size_t, size_t> parse_range(const std::string& range_str) {
    size_t sep = range_str.find(':');
    if (sep == std::string::npos) {
        sep = range_str.find('-');
    }
    if (sep == std::string::npos) {
        throw std::runtime_error(
            "Неверный формат диапазона адресов. Ожидается <start>:<end> (например, 0:30)");
    }

    std::string left = range_str.substr(0, sep);
    std::string right = range_str.substr(sep + 1);
    if (left.empty() || right.empty()) {
        throw std::runtime_error("Границы диапазона адресов не могут быть пустыми");
    }

    size_t start = std::stoull(left, nullptr, 0);
    size_t end = std::stoull(right, nullptr, 0);
    if (start > end || end >= kDataMemorySize) {
        throw std::runtime_error("Некорректные границы диапазона памяти: " + range_str);
    }
    return {start, end};
}

InterpreterArgs parse_cli(int argc, char* argv[]) {
    InterpreterArgs args;
    bool has_range = false;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if ((arg == "-i" || arg == "--input") && i + 1 < argc) {
            args.binary_path = argv[++i];
        } else if ((arg == "-o" || arg == "--output") && i + 1 < argc) {
            args.dump_path = argv[++i];
        } else if ((arg == "-r" || arg == "--range") && i + 1 < argc) {
            auto [s, e] = parse_range(argv[++i]);
            args.range_start = s;
            args.range_end = e;
            has_range = true;
        } else if (args.binary_path.empty() && arg[0] != '-') {
            args.binary_path = arg;
        } else if (args.dump_path.empty() && arg[0] != '-') {
            args.dump_path = arg;
        } else if (!has_range && arg[0] != '-') {
            auto [s, e] = parse_range(arg);
            args.range_start = s;
            args.range_end = e;
            has_range = true;
        } else {
            throw std::runtime_error("Неизвестный или неполный аргумент: " + arg);
        }
    }

    if (args.binary_path.empty() || args.dump_path.empty() || !has_range) {
        throw std::runtime_error(
            "Использование: interpreter <program.bin> <dump.csv> <start>:<end>");
    }
    return args;
}

std::vector<EncodedInstruction> load_instruction_memory(const std::string& filepath) {
    std::ifstream file(filepath, std::ios::binary);
    if (!file.is_open()) {
        throw std::runtime_error("Не удалось открыть бинарный файл: " + filepath);
    }

    std::vector<uint8_t> raw((std::istreambuf_iterator<char>(file)),
                             std::istreambuf_iterator<char>());
    if (raw.size() % kInstructionSize != 0) {
        throw std::runtime_error("Размер бинарного файла не кратен 6 байтам");
    }

    std::vector<EncodedInstruction> code_mem;
    code_mem.reserve(raw.size() / kInstructionSize);
    for (size_t offset = 0; offset < raw.size(); offset += kInstructionSize) {
        EncodedInstruction word{};
        for (size_t j = 0; j < kInstructionSize; ++j) {
            word[j] = raw[offset + j];
        }
        code_mem.push_back(word);
    }
    return code_mem;
}

uint32_t compute_popcnt(uint32_t value) {
    uint32_t count = 0;
    while (value != 0) {
        value &= (value - 1);
        ++count;
    }
    return count;
}

class VirtualMachine {
public:
    VirtualMachine() : data_memory_(kDataMemorySize, 0) {
        registers_.fill(0);
    }

    void run(const std::vector<EncodedInstruction>& code_memory) {
        for (size_t pc = 0; pc < code_memory.size(); ++pc) {
            Instruction ins = decode_instruction(code_memory[pc]);
            execute(ins);
        }
    }

    void save_csv_dump(const std::string& filepath, size_t start, size_t end) const {
        std::ofstream out(filepath);
        if (!out.is_open()) {
            throw std::runtime_error("Не удалось открыть файл для дампа памяти: " + filepath);
        }

        out << "address,value\n";
        for (size_t addr = start; addr <= end; ++addr) {
            out << addr << "," << data_memory_[addr] << "\n";
        }
        if (!out.good()) {
            throw std::runtime_error("Ошибка записи CSV-дампа в файл: " + filepath);
        }
    }

private:
    std::array<uint32_t, kRegisterCount> registers_;
    std::vector<uint32_t> data_memory_;

    void check_register(uint64_t reg_idx) const {
        if (reg_idx >= kRegisterCount) {
            throw std::runtime_error("Выход за пределы регистрового файла: R" +
                                     std::to_string(reg_idx));
        }
    }

    void check_memory(uint64_t addr) const {
        if (addr >= kDataMemorySize) {
            throw std::runtime_error("Выход за пределы памяти данных по адресу: " +
                                     std::to_string(addr));
        }
    }

    void execute(const Instruction& ins) {
        switch (ins.a) {
            case 6: { // load_const: reg[C] = B
                check_register(ins.c);
                registers_[ins.c] = static_cast<uint32_t>(ins.b);
                break;
            }
            case 119: { // read_mem: reg[B] = mem[C]
                check_register(ins.b);
                check_memory(ins.c);
                registers_[ins.b] = data_memory_[ins.c];
                break;
            }
            case 53: { // write_mem: mem[reg[B]] = reg[C]
                check_register(ins.b);
                check_register(ins.c);
                uint32_t target_addr = registers_[ins.b];
                check_memory(target_addr);
                data_memory_[target_addr] = registers_[ins.c];
                break;
            }
            case 49: { // popcnt: reg[B] = popcnt(mem[reg[C]])
                check_register(ins.b);
                check_register(ins.c);
                uint32_t source_addr = registers_[ins.c];
                check_memory(source_addr);
                registers_[ins.b] = compute_popcnt(data_memory_[source_addr]);
                break;
            }
            default:
                throw std::runtime_error("Неизвестная команда A=" + std::to_string(ins.a));
        }
    }
};

int main(int argc, char* argv[]) {
    try {
        InterpreterArgs args = parse_cli(argc, argv);
        std::vector<EncodedInstruction> code_memory = load_instruction_memory(args.binary_path);

        VirtualMachine vm;
        vm.run(code_memory);
        vm.save_csv_dump(args.dump_path, args.range_start, args.range_end);

        std::cout << "Выполнение завершено. Дамп памяти [" << args.range_start << ".."
                  << args.range_end << "] сохранен в " << args.dump_path << "\n";
    } catch (const std::exception& ex) {
        std::cerr << "Ошибка интерпретатора: " << ex.what() << "\n";
        return 1;
    }
    return 0;
}