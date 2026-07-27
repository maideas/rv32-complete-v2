/*******************************************************************************
 * RISC-V RV32M and RV32C Opcode Generator Tests
 ******************************************************************************/

#include "riscv_rv32m_opgen.hpp"
#include "riscv_rv32c_opgen.hpp"
#include "riscv_rv32m.hpp"
#include "riscv_rv32c.hpp"
#include <iostream>
#include <iomanip>
#include <set>

namespace m_opgen = riscv::rv32m::opgen;
namespace c_opgen = riscv::rv32c::opgen;
namespace m_decoder = riscv::rv32m;
namespace c_decoder = riscv::rv32c;

// ============================================================================
// RV32M Tests
// ============================================================================

void test_rv32m_opgen() {
    std::cout << "========================================" << std::endl;
    std::cout << "RV32M Opcode Generator Test" << std::endl;
    std::cout << "========================================" << std::endl;
    
    m_opgen::OpcodeGenerator gen(12345);
    m_decoder::Decoder decoder;
    
    // Test 1: Generate one of each instruction type
    std::cout << "\n--- Generate each M instruction type ---\n" << std::endl;
    
    for (int i = 0; i < static_cast<int>(m_opgen::InstrType::COUNT); i++) {
        auto type = static_cast<m_opgen::InstrType>(i);
        uint32_t opcode = gen.generate(type);
        auto decoded = decoder.decode(opcode);
        
        std::cout << std::setw(8) << m_opgen::OpcodeGenerator::instr_name(type) << ": "
                  << "0x" << std::hex << std::setfill('0') << std::setw(8) << opcode
                  << std::dec << std::setfill(' ')
                  << "  ->  " << decoded.mnemonic() << std::endl;
    }
    
    // Test 2: Generate many random opcodes
    std::cout << "\n--- Generate 1000 random M opcodes ---\n" << std::endl;
    
    int valid_count = 0;
    int invalid_count = 0;
    std::set<std::string> seen_types;
    
    for (int i = 0; i < 1000; i++) {
        uint32_t opcode = gen.generate_random();
        auto decoded = decoder.decode(opcode);
        
        if (decoded.type != m_decoder::InstrType::ILLEGAL) {
            valid_count++;
            std::string mnem = decoded.mnemonic();
            size_t space = mnem.find(' ');
            if (space != std::string::npos) {
                seen_types.insert(mnem.substr(0, space));
            }
        } else {
            invalid_count++;
            std::cout << "Invalid: 0x" << std::hex << opcode << std::dec << std::endl;
        }
    }
    
    std::cout << "Valid:   " << valid_count << std::endl;
    std::cout << "Invalid: " << invalid_count << std::endl;
    std::cout << "Types seen: ";
    for (const auto& t : seen_types) std::cout << t << " ";
    std::cout << std::endl;
    
    // Test 3: Category generators
    std::cout << "\n--- Category generators ---\n" << std::endl;
    
    std::cout << "Multiply instructions:" << std::endl;
    for (int i = 0; i < 4; i++) {
        uint32_t opcode = gen.generate_multiply();
        auto decoded = decoder.decode(opcode);
        std::cout << "  " << decoded.mnemonic() << std::endl;
    }
    
    std::cout << "\nDivide instructions:" << std::endl;
    for (int i = 0; i < 4; i++) {
        uint32_t opcode = gen.generate_divide();
        auto decoded = decoder.decode(opcode);
        std::cout << "  " << decoded.mnemonic() << std::endl;
    }
    
    if (invalid_count == 0) {
        std::cout << "\n[RV32M TESTS PASSED]" << std::endl;
    } else {
        std::cout << "\n[RV32M TESTS FAILED]" << std::endl;
    }
}

// ============================================================================
// RV32C Tests
// ============================================================================

void test_rv32c_opgen() {
    std::cout << "\n========================================" << std::endl;
    std::cout << "RV32C Opcode Generator Test" << std::endl;
    std::cout << "========================================" << std::endl;
    
    c_opgen::OpcodeGenerator gen(12345);
    c_decoder::Decoder decoder;
    
    // Test 1: Generate one of each instruction type
    std::cout << "\n--- Generate each C instruction type ---\n" << std::endl;
    
    for (int i = 0; i < static_cast<int>(c_opgen::InstrType::COUNT); i++) {
        auto type = static_cast<c_opgen::InstrType>(i);
        uint16_t opcode = gen.generate(type);
        auto decoded = decoder.decode(opcode);
        
        std::cout << std::setw(12) << c_opgen::OpcodeGenerator::instr_name(type) << ": "
                  << "0x" << std::hex << std::setfill('0') << std::setw(4) << opcode
                  << std::dec << std::setfill(' ')
                  << "  ->  " << decoded.mnemonic() << std::endl;
    }
    
    // Test 2: Generate many random opcodes
    std::cout << "\n--- Generate 5000 random C opcodes ---\n" << std::endl;
    
    int valid_count = 0;
    int invalid_count = 0;
    std::set<std::string> seen_types;
    
    for (int i = 0; i < 5000; i++) {
        uint16_t opcode = gen.generate_random();
        auto decoded = decoder.decode(opcode);
        
        if (decoded.type != c_decoder::InstrType::ILLEGAL) {
            valid_count++;
            std::string mnem = decoded.mnemonic();
            size_t space = mnem.find(' ');
            if (space != std::string::npos) {
                seen_types.insert(mnem.substr(0, space));
            } else {
                seen_types.insert(mnem);
            }
        } else {
            invalid_count++;
            std::cout << "Invalid: 0x" << std::hex << opcode << std::dec << std::endl;
        }
    }
    
    std::cout << "Valid:   " << valid_count << std::endl;
    std::cout << "Invalid: " << invalid_count << std::endl;
    std::cout << "Unique types seen: " << seen_types.size() << std::endl;
    std::cout << "Types: ";
    for (const auto& t : seen_types) std::cout << t << " ";
    std::cout << std::endl;
    
    // Test 3: Verify immediate constraints
    std::cout << "\n--- Verify immediate constraints ---\n" << std::endl;
    
    // C.ADDI4SPN: nzuimm must be non-zero, word-aligned (4-1020)
    std::cout << "C.ADDI4SPN (nzuimm range 4-1020, word-aligned):" << std::endl;
    uint32_t min_imm = UINT32_MAX, max_imm = 0;
    bool all_word_aligned = true;
    for (int i = 0; i < 500; i++) {
        uint16_t opcode = gen.generate(c_opgen::InstrType::C_ADDI4SPN);
        auto decoded = decoder.decode(opcode);
        uint32_t imm = decoded.imm;
        if (imm < min_imm) min_imm = imm;
        if (imm > max_imm) max_imm = imm;
        if (imm & 0x3) all_word_aligned = false;
    }
    std::cout << "  Min: " << min_imm << ", Max: " << max_imm << std::endl;
    std::cout << "  All word-aligned: " << (all_word_aligned ? "YES" : "NO") << std::endl;
    std::cout << "  All non-zero: " << (min_imm > 0 ? "YES" : "NO") << std::endl;
    
    // C.LW/C.SW: word-aligned offset
    std::cout << "\nC.LW (word-aligned offset 0-124):" << std::endl;
    min_imm = UINT32_MAX; max_imm = 0;
    all_word_aligned = true;
    for (int i = 0; i < 500; i++) {
        uint16_t opcode = gen.generate(c_opgen::InstrType::C_LW);
        auto decoded = decoder.decode(opcode);
        uint32_t imm = decoded.imm;
        if (imm < min_imm) min_imm = imm;
        if (imm > max_imm) max_imm = imm;
        if (imm & 0x3) all_word_aligned = false;
    }
    std::cout << "  Min: " << min_imm << ", Max: " << max_imm << std::endl;
    std::cout << "  All word-aligned: " << (all_word_aligned ? "YES" : "NO") << std::endl;
    
    // C.J/C.JAL: 12-bit signed, half-word aligned
    std::cout << "\nC.J (12-bit signed offset, half-word aligned):" << std::endl;
    int32_t min_signed = INT32_MAX, max_signed = INT32_MIN;
    bool all_half_aligned = true;
    for (int i = 0; i < 500; i++) {
        uint16_t opcode = gen.generate(c_opgen::InstrType::C_J);
        auto decoded = decoder.decode(opcode);
        int32_t imm = decoded.imm;
        if (imm < min_signed) min_signed = imm;
        if (imm > max_signed) max_signed = imm;
        if (imm & 0x1) all_half_aligned = false;
    }
    std::cout << "  Min: " << min_signed << ", Max: " << max_signed << std::endl;
    std::cout << "  All half-word aligned: " << (all_half_aligned ? "YES" : "NO") << std::endl;
    
    // Test 4: Category generators
    std::cout << "\n--- Category generators ---\n" << std::endl;
    
    std::cout << "ALU instructions:" << std::endl;
    for (int i = 0; i < 5; i++) {
        uint16_t opcode = gen.generate_alu();
        auto decoded = decoder.decode(opcode);
        std::cout << "  " << decoded.mnemonic() << std::endl;
    }
    
    std::cout << "\nMemory instructions:" << std::endl;
    for (int i = 0; i < 5; i++) {
        uint16_t opcode = gen.generate_memory();
        auto decoded = decoder.decode(opcode);
        std::cout << "  " << decoded.mnemonic() << std::endl;
    }
    
    std::cout << "\nControl flow instructions:" << std::endl;
    for (int i = 0; i < 5; i++) {
        uint16_t opcode = gen.generate_control_flow();
        auto decoded = decoder.decode(opcode);
        std::cout << "  " << decoded.mnemonic() << std::endl;
    }
    
    std::cout << "\nNo control flow (safe linear):" << std::endl;
    for (int i = 0; i < 5; i++) {
        uint16_t opcode = gen.generate_no_control_flow();
        auto decoded = decoder.decode(opcode);
        std::cout << "  " << decoded.mnemonic() << std::endl;
    }
    
    // Test 5: Sequence generation
    std::cout << "\n--- Sequence generation ---\n" << std::endl;
    
    auto seq = gen.generate_linear_sequence(10);
    std::cout << "Linear sequence (10 instructions):" << std::endl;
    for (size_t i = 0; i < seq.size(); i++) {
        auto decoded = decoder.decode(seq[i]);
        std::cout << "  [" << i << "] 0x" << std::hex << std::setfill('0')
                  << std::setw(4) << seq[i] << std::dec << std::setfill(' ')
                  << "  " << decoded.mnemonic() << std::endl;
    }
    
    if (invalid_count == 0) {
        std::cout << "\n[RV32C TESTS PASSED]" << std::endl;
    } else {
        std::cout << "\n[RV32C TESTS FAILED]" << std::endl;
    }
}

// ============================================================================
// Main
// ============================================================================

int main() {
    test_rv32m_opgen();
    test_rv32c_opgen();
    
    std::cout << "\n========================================" << std::endl;
    std::cout << "ALL EXTENSION GENERATOR TESTS COMPLETE" << std::endl;
    std::cout << "========================================" << std::endl;
    
    return 0;
}
