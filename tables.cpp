#include "parser.h"

#include <cctype>
#include <stdexcept>
#include <vector>

namespace {
struct Symbol {
    std::string name;
    std::string type;
    int address;
};

struct Instruction {
    std::string opcode;
    std::string operand;
};

std::vector<Symbol> symbols;
std::vector<Instruction> instructions;

std::string lowercase(std::string name)
{
    for (char& ch : name) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return name;
}
}

int instr_address = 1;

// Look up a variable by name, ignoring case.
int get_address(const std::string& name, std::string& type)
{
    const std::string key = lowercase(name);
    for (const Symbol& symbol : symbols) {
        if (lowercase(symbol.name) == key) {
            type = symbol.type;
            return symbol.address;
        }
    }
    type.clear();
    return -1;
}

// A duplicate declaration leaves the original entry in place.
bool insert_symbol(const std::string& name, const std::string& type)
{
    std::string existingType;
    if (get_address(name, existingType) != -1) {
        return false;
    }
    int address = 10000 + static_cast<int>(symbols.size());
    symbols.push_back({name, type, address});
    return true;
}

// Append an instruction and return its listing number.
int gen_instr(const std::string& opcode, const std::string& operand)
{
    instructions.push_back({opcode, operand});
    return instr_address++;
}

// Jump addresses start at 1. Vector indexes start at 0.
void back_patch(int jumpAddress, int targetAddress)
{
    if (jumpAddress < 1 || jumpAddress >= instr_address ||
        targetAddress < 1 || targetAddress > instr_address) {
        throw std::out_of_range("Invalid jump address");
    }
    Instruction& jump = instructions[jumpAddress - 1];
    if (jump.opcode != "JUMP" && jump.opcode != "JUMPZ") {
        throw std::logic_error("Expected a jump instruction");
    }
    jump.operand = std::to_string(targetAddress);
}

void print_tables(std::ostream& out)
{
    out << "\nAssembly Code\n";
    for (std::size_t i = 0; i < instructions.size(); ++i) {
        const Instruction& instruction = instructions[i];
        out << i + 1 << '\t' << instruction.opcode;
        if (!instruction.operand.empty()) {
            out << '\t' << instruction.operand;
        }
        out << '\n';
    }

    out << "\nSymbol Table\nIdentifier\tMemoryLocation\tType\n";
    for (const Symbol& symbol : symbols) {
        out << symbol.name << '\t' << symbol.address << '\t' << symbol.type << '\n';
    }
}
