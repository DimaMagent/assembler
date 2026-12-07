#include <array>
#include <cctype>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
#include <clocale>

constexpr size_t kInstructionSize = 6;
using EncodedInstruction = std::array<uint8_t, kInstructionSize>;

struct Instruction {
    std::string mnemonic;
    uint32_t a = 0;
    uint64_t b = 0;
    uint64_t c = 0;
    bool has_b = false;
    bool has_c = false;
};

struct CliArgs {
    std::string input_path;
    std::string output_path;
    bool test_mode = false;
};

std::string trim(const std::string& str) {
    size_t first = 0;
    while (first < str.size() && std::isspace(static_cast<unsigned char>(str[first]))) {
        ++first;
    }
    size_t last = str.size();
    while (last > first && std::isspace(static_cast<unsigned char>(str[last - 1]))) {
        --last;
    }
    return str.substr(first, last - first);
}

std::string strip_comment(const std::string& line) {
    size_t pos = line.find('#');
    if (pos != std::string::npos) {
        return line.substr(0, pos);
    }
    return line;
}

uint32_t opcode_from_mnemonic(const std::string& op) {
    if (op == "load_const") {
        return 6;
    }
    if (op == "read_mem") {
        return 119;
    }
    if (op == "write_mem") {
        return 53;
    }
    if (op == "popcnt") {
        return 49;
    }
    throw std::runtime_error("Неизвестная команда: " + op);
}

std::string mnemonic_from_opcode(uint32_t a) {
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

void validate_instruction(const Instruction& ins, size_t line_num) {
    if (!ins.has_b || !ins.has_c) {
        throw std::runtime_error("Строка " + std::to_string(line_num) +
                                 ": для команды требуются поля B и C");
    }
    switch (ins.a) {
        case 6:
            if (ins.b >= (1ULL << 29) || ins.c >= (1ULL << 5)) {
                throw std::runtime_error("Переполнение полей для команды A=6");
            }
            break;
        case 119:
            if (ins.b >= (1ULL << 5) || ins.c >= (1ULL << 17)) {
                throw std::runtime_error("Переполнение полей для команды A=119");
            }
            break;
        case 53:
        case 49:
            if (ins.b >= (1ULL << 5) || ins.c >= (1ULL << 5)) {
                throw std::runtime_error("Переполнение полей для команды A=" +
                                         std::to_string(ins.a));
            }
            break;
        default:
            throw std::runtime_error("Неподдерживаемый код операции A=" + std::to_string(ins.a));
    }
}

void parse_kv(const std::string& kv, Instruction& ins, bool& has_a, size_t line_num) {
    size_t colon = kv.find(':');
    if (colon == std::string::npos) {
        throw std::runtime_error("Синтаксическая ошибка YAML в строке " + std::to_string(line_num));
    }
    std::string key = trim(kv.substr(0, colon));
    std::string val = trim(kv.substr(colon + 1));

    if (val.size() >= 2 &&
        ((val.front() == '"' && val.back() == '"') || (val.front() == '\'' && val.back() == '\''))) {
        val = val.substr(1, val.size() - 2);
    }

    if (key == "op") {
        ins.mnemonic = val;
        if (!has_a) {
            ins.a = opcode_from_mnemonic(val);
            has_a = true;
        }
    } else if (key == "A") {
        ins.a = static_cast<uint32_t>(std::stoul(val, nullptr, 0));
        has_a = true;
        if (ins.mnemonic.empty()) {
            ins.mnemonic = mnemonic_from_opcode(ins.a);
        }
    } else if (key == "B") {
        ins.b = std::stoull(val, nullptr, 0);
        ins.has_b = true;
    } else if (key == "C") {
        ins.c = std::stoull(val, nullptr, 0);
        ins.has_c = true;
    } else {
        throw std::runtime_error("Неизвестный ключ '" + key + "' в строке " +
                                 std::to_string(line_num));
    }
}

std::vector<Instruction> parse_yaml_program(const std::string& filepath) {
    std::ifstream file(filepath);
    if (!file.is_open()) {
        throw std::runtime_error("Не удалось открыть исходный файл: " + filepath);
    }

    std::vector<Instruction> program;
    Instruction current;
    bool in_item = false;
    bool has_a = false;
    std::string raw_line;
    size_t line_num = 0;

    while (std::getline(file, raw_line)) {
        ++line_num;
        std::string line = trim(strip_comment(raw_line));
        if (line.empty() || line == "program:" || line == "---" || line == "...") {
            continue;
        }

        if (line[0] == '-') {
            if (in_item) {
                if (!has_a) {
                    throw std::runtime_error("Отсутствует код операции перед строкой " +
                                             std::to_string(line_num));
                }
                validate_instruction(current, line_num);
                program.push_back(current);
            }
            current = Instruction{};
            in_item = true;
            has_a = false;

            std::string rest = trim(line.substr(1));
            if (!rest.empty()) {
                parse_kv(rest, current, has_a, line_num);
            }
        } else {
            if (!in_item) {
                throw std::runtime_error("Ожидался элемент списка '-' в строке " +
                                         std::to_string(line_num));
            }
            parse_kv(line, current, has_a, line_num);
        }
    }

    if (in_item) {
        if (!has_a) {
            throw std::runtime_error("Отсутствует код операции в последней команде");
        }
        validate_instruction(current, line_num);
        program.push_back(current);
    }

    return program;
}

EncodedInstruction encode_instruction(const Instruction& ins) {
    uint64_t packed = static_cast<uint64_t>(ins.a & 0x7FU);

    switch (ins.a) {
        case 6:
            // A: биты 0-6, B: биты 7-35 (29 бит), C: биты 36-40 (5 бит)
            packed |= (ins.b & 0x1FFFFFFFULL) << 7;
            packed |= (ins.c & 0x1FULL) << 36;
            break;
        case 119:
            // A: биты 0-6, B: биты 7-11 (5 бит), C: биты 12-28 (17 бит)
            packed |= (ins.b & 0x1FULL) << 7;
            packed |= (ins.c & 0x1FFFFULL) << 12;
            break;
        case 53:
        case 49:
            // A: биты 0-6, B: биты 7-11 (5 бит), C: биты 12-16 (5 бит)
            packed |= (ins.b & 0x1FULL) << 7;
            packed |= (ins.c & 0x1FULL) << 12;
            break;
        default:
            throw std::runtime_error("Неизвестный код операции при кодировании: " +
                                     std::to_string(ins.a));
    }

    EncodedInstruction bytes{};
    for (size_t i = 0; i < kInstructionSize; ++i) {
        bytes[i] = static_cast<uint8_t>((packed >> (i * 8)) & 0xFFULL);
    }
    return bytes;
}

std::vector<EncodedInstruction> assemble_program(const std::vector<Instruction>& ir) {
    std::vector<EncodedInstruction> machine_code;
    machine_code.reserve(ir.size());
    for (const auto& ins : ir) {
        machine_code.push_back(encode_instruction(ins));
    }
    return machine_code;
}

void write_binary_file(const std::string& filepath,
                       const std::vector<EncodedInstruction>& machine_code) {
    std::ofstream out(filepath, std::ios::binary);
    if (!out.is_open()) {
        throw std::runtime_error("Не удалось открыть выходной бинарный файл: " + filepath);
    }
    for (const auto& bytes : machine_code) {
        out.write(reinterpret_cast<const char*>(bytes.data()),
                  static_cast<std::streamsize>(bytes.size()));
    }
    if (!out.good()) {
        throw std::runtime_error("Ошибка записи в бинарный файл: " + filepath);
    }
}

void print_machine_code_bytes(const std::vector<EncodedInstruction>& machine_code) {
    std::ios_base::fmtflags flags(std::cout.flags());
    for (const auto& bytes : machine_code) {
        for (size_t i = 0; i < bytes.size(); ++i) {
            if (i > 0) {
                std::cout << ", ";
            }
            std::cout << "0x" << std::uppercase << std::hex << std::setw(2) << std::setfill('0')
                      << static_cast<unsigned int>(bytes[i]);
        }
        std::cout << "\n";
    }
    std::cout.flags(flags);
}

CliArgs parse_cli(int argc, char* argv[]) {
    CliArgs args;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "-t" || arg == "--test") {
            args.test_mode = true;
        } else if ((arg == "-i" || arg == "--input") && i + 1 < argc) {
            args.input_path = argv[++i];
        } else if ((arg == "-o" || arg == "--output") && i + 1 < argc) {
            args.output_path = argv[++i];
        } else if (args.input_path.empty() && arg[0] != '-') {
            args.input_path = arg;
        } else if (args.output_path.empty() && arg[0] != '-') {
            args.output_path = arg;
        } else {
            throw std::runtime_error("Неизвестный или неполный аргумент: " + arg);
        }
    }

    if (args.input_path.empty() || args.output_path.empty()) {
        throw std::runtime_error("Использование: assembler <input.yaml> <output.bin> [--test]");
    }
    return args;
}

int main(int argc, char* argv[]) {
 	setlocale(LC_ALL, "Russian");
    try {
        CliArgs args = parse_cli(argc, argv);
        std::vector<Instruction> ir = parse_yaml_program(args.input_path);
        std::vector<EncodedInstruction> machine_code = assemble_program(ir);

        write_binary_file(args.output_path, machine_code);
        std::cout << "Number of assembled instructions: " << machine_code.size() << "\n";

        if (args.test_mode) {
            print_machine_code_bytes(machine_code);
        }
    } catch (const std::exception& ex) {
        std::cerr << "Ошибка: " << ex.what() << "\n";
        return 1;
    }
    return 0;
}