/*******************************************************************************
 * RISC-V RV32I Opcode Generator Test
 ******************************************************************************/

#include "riscv_rv32i_opgen.hpp"
#include "riscv_rv32i.hpp"
#include <iostream>
#include <iomanip>
#include <set>

// Namespace aliases
namespace opgen = riscv::rv32i::opgen;
namespace decoder_ns = riscv::rv32i;

int main() {
    std::cout << "========================================" << std::endl;
    std::cout << "RV32I Opcode Generator Test" << std::endl;
    std::cout << "========================================" << std::endl;
    
    opgen::OpcodeGenerator gen(12345);  // Fixed seed for reproducibility
    decoder_ns::Decoder decoder;
    
    // Test 1: Generate one of each instruction type
    std::cout << "\n--- Test 1: Generate each instruction type ---\n" << std::endl;
    
    for (int i = 0; i < static_cast<int>(opgen::InstrType::COUNT); i++) {
        auto type = static_cast<opgen::InstrType>(i);
        uint32_t opcode = gen.generate(type);
        auto decoded = decoder.decode(opcode);
        
        std::cout << std::setw(10) << opgen::OpcodeGenerator::instr_name(type) << ": "
                  << "0x" << std::hex << std::setfill('0') << std::setw(8) << opcode
                  << std::dec << std::setfill(' ')
                  << "  ->  " << decoded.mnemonic() << std::endl;
    }
    
    // Test 2: Generate many random opcodes and verify all are valid
    std::cout << "\n--- Test 2: Generate 10000 random opcodes ---\n" << std::endl;
    
    int valid_count = 0;
    int invalid_count = 0;
    std::set<std::string> seen_types;
    
    for (int i = 0; i < 10000; i++) {
        uint32_t opcode = gen.generate_random();
        auto decoded = decoder.decode(opcode);
        
        if (decoded.type != decoder_ns::InstrType::ILLEGAL) {
            valid_count++;
            // Extract instruction name from mnemonic (first word)
            std::string mnem = decoded.mnemonic();
            size_t space = mnem.find(' ');
            if (space != std::string::npos) {
                seen_types.insert(mnem.substr(0, space));
            } else {
                seen_types.insert(mnem);
            }
        } else {
            invalid_count++;
            std::cout << "Invalid opcode generated: 0x" << std::hex << opcode << std::dec << std::endl;
        }
    }
    
    std::cout << "Valid:   " << valid_count << std::endl;
    std::cout << "Invalid: " << invalid_count << std::endl;
    std::cout << "Unique instruction types seen: " << seen_types.size() << std::endl;
    std::cout << "Types: ";
    for (const auto& t : seen_types) {
        std::cout << t << " ";
    }
    std::cout << std::endl;
    
    // Test 3: Verify immediate ranges
    std::cout << "\n--- Test 3: Sample immediate values ---\n" << std::endl;
    
    std::cout << "ADDI samples (checking 12-bit signed imm):" << std::endl;
    int32_t min_imm = INT32_MAX, max_imm = INT32_MIN;
    for (int i = 0; i < 1000; i++) {
        uint32_t opcode = gen.generate(opgen::InstrType::ADDI);
        auto decoded = decoder.decode(opcode);
        if (decoded.imm < min_imm) min_imm = decoded.imm;
        if (decoded.imm > max_imm) max_imm = decoded.imm;
    }
    std::cout << "  Min imm: " << min_imm << " (expected ~-2048)" << std::endl;
    std::cout << "  Max imm: " << max_imm << " (expected ~2047)" << std::endl;
    
    std::cout << "\nBranch offset samples (checking 13-bit signed, even):" << std::endl;
    min_imm = INT32_MAX; max_imm = INT32_MIN;
    bool all_even = true;
    for (int i = 0; i < 1000; i++) {
        uint32_t opcode = gen.generate(opgen::InstrType::BEQ);
        auto decoded = decoder.decode(opcode);
        if (decoded.imm < min_imm) min_imm = decoded.imm;
        if (decoded.imm > max_imm) max_imm = decoded.imm;
        if (decoded.imm & 1) all_even = false;
    }
    std::cout << "  Min offset: " << min_imm << " (expected ~-4096)" << std::endl;
    std::cout << "  Max offset: " << max_imm << " (expected ~4094)" << std::endl;
    std::cout << "  All even: " << (all_even ? "YES" : "NO") << std::endl;
    
    std::cout << "\nJAL offset samples (checking 21-bit signed, even):" << std::endl;
    min_imm = INT32_MAX; max_imm = INT32_MIN;
    all_even = true;
    for (int i = 0; i < 1000; i++) {
        uint32_t opcode = gen.generate(opgen::InstrType::JAL);
        auto decoded = decoder.decode(opcode);
        if (decoded.imm < min_imm) min_imm = decoded.imm;
        if (decoded.imm > max_imm) max_imm = decoded.imm;
        if (decoded.imm & 1) all_even = false;
    }
    std::cout << "  Min offset: " << min_imm << " (expected ~-1048576)" << std::endl;
    std::cout << "  Max offset: " << max_imm << " (expected ~1048574)" << std::endl;
    std::cout << "  All even: " << (all_even ? "YES" : "NO") << std::endl;
    
    std::cout << "\nShift amount samples (checking 0-31):" << std::endl;
    uint32_t min_shamt = 32, max_shamt = 0;
    for (int i = 0; i < 1000; i++) {
        uint32_t opcode = gen.generate(opgen::InstrType::SLLI);
        auto decoded = decoder.decode(opcode);
        uint32_t shamt = decoded.imm & 0x1F;
        if (shamt < min_shamt) min_shamt = shamt;
        if (shamt > max_shamt) max_shamt = shamt;
    }
    std::cout << "  Min shamt: " << min_shamt << " (expected 0)" << std::endl;
    std::cout << "  Max shamt: " << max_shamt << " (expected 31)" << std::endl;
    
    // Test 4: Category generators
    std::cout << "\n--- Test 4: Category generators ---\n" << std::endl;
    
    std::cout << "ALU instructions:" << std::endl;
    for (int i = 0; i < 5; i++) {
        uint32_t opcode = gen.generate_alu();
        auto decoded = decoder.decode(opcode);
        std::cout << "  " << decoded.mnemonic() << std::endl;
    }
    
    std::cout << "\nMemory instructions:" << std::endl;
    for (int i = 0; i < 5; i++) {
        uint32_t opcode = gen.generate_memory();
        auto decoded = decoder.decode(opcode);
        std::cout << "  " << decoded.mnemonic() << std::endl;
    }
    
    std::cout << "\nBranch instructions:" << std::endl;
    for (int i = 0; i < 5; i++) {
        uint32_t opcode = gen.generate_branch();
        auto decoded = decoder.decode(opcode);
        std::cout << "  " << decoded.mnemonic() << std::endl;
    }
    
    std::cout << "\nNo control flow (safe for linear execution):" << std::endl;
    for (int i = 0; i < 5; i++) {
        uint32_t opcode = gen.generate_no_control_flow();
        auto decoded = decoder.decode(opcode);
        std::cout << "  " << decoded.mnemonic() << std::endl;
    }
    
    // Test 5: Sequence generation
    std::cout << "\n--- Test 5: Sequence generation ---\n" << std::endl;
    
    auto seq = gen.generate_linear_sequence(10);
    std::cout << "Linear sequence (10 instructions):" << std::endl;
    for (size_t i = 0; i < seq.size(); i++) {
        auto decoded = decoder.decode(seq[i]);
        std::cout << "  [" << i << "] 0x" << std::hex << std::setfill('0') 
                  << std::setw(8) << seq[i] << std::dec << std::setfill(' ')
                  << "  " << decoded.mnemonic() << std::endl;
    }
    
    // Final summary
    std::cout << "\n========================================" << std::endl;
    if (invalid_count == 0) {
        std::cout << "ALL TESTS PASSED!" << std::endl;
    } else {
        std::cout << "SOME TESTS FAILED!" << std::endl;
    }
    std::cout << "========================================" << std::endl;
    
    return invalid_count > 0 ? 1 : 0;
}
