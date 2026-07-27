/*******************************************************************************
 * RISC-V Unified Model Test Suite
 ******************************************************************************/

#include "riscv_cpu.hpp"
#include <iostream>
#include <cassert>
#include <cstdio>

using namespace riscv;

#define TEST(name) std::cout << "\n=== Testing " << name << " ===" << std::endl
#define CHECK(cond, msg) do { \
    if (!(cond)) { \
        std::cerr << "FAIL: " << msg << std::endl; \
        return false; \
    } \
} while(0)
#define PASS(name) std::cout << "PASS: " << name << std::endl; return true

// ============================================================================
// Test Bus Interface
// ============================================================================

bool test_bus_interface() {
    TEST("Bus Interface");
    
    SimpleMemory mem(1024);
    
    // Test byte access
    mem.write8(0, 0xAB);
    CHECK(mem.read8(0) == 0xAB, "Byte write/read");
    
    // Test half-word access
    mem.write16(4, 0x1234);
    CHECK(mem.read16(4) == 0x1234, "Half-word write/read");
    
    // Test word access
    mem.write32(8, 0xDEADBEEF);
    CHECK(mem.read32(8) == 0xDEADBEEF, "Word write/read");
    
    // Test little-endian ordering
    CHECK(mem.read8(8) == 0xEF, "Little-endian byte 0");
    CHECK(mem.read8(9) == 0xBE, "Little-endian byte 1");
    CHECK(mem.read8(10) == 0xAD, "Little-endian byte 2");
    CHECK(mem.read8(11) == 0xDE, "Little-endian byte 3");
    
    PASS("Bus Interface");
}

// ============================================================================
// Test Register File
// ============================================================================

bool test_regfile() {
    TEST("Register File");
    
    RegFile regs;
    
    // x0 is hardwired to zero
    regs.write(0, 0xFFFFFFFF);
    CHECK(regs.read(0) == 0, "x0 hardwired to zero");
    
    // Other registers work normally
    regs.write(1, 0x12345678);
    CHECK(regs.read(1) == 0x12345678, "x1 read/write");
    
    regs.write(31, 0xABCDEF00);
    CHECK(regs.read(31) == 0xABCDEF00, "x31 read/write");
    
    PASS("Register File");
}

// ============================================================================
// Test RV32I Instructions
// ============================================================================

bool test_rv32i_basic() {
    TEST("RV32I Basic Instructions");
    
    System sys;
    
    // Test program: ADDI, ADD, SUB
    uint32_t program[] = {
        0x00500093,  // addi x1, x0, 5      ; x1 = 5
        0x00300113,  // addi x2, x0, 3      ; x2 = 3
        0x002081B3,  // add x3, x1, x2      ; x3 = 8
        0x40208233,  // sub x4, x1, x2      ; x4 = 2
        0x00000073,  // ecall               ; trap
    };
    
    sys.load_program(0, program, 5);
    sys.run(100);
    
    CHECK(sys.cpu.regs.read(1) == 5, "ADDI x1");
    CHECK(sys.cpu.regs.read(2) == 3, "ADDI x2");
    CHECK(sys.cpu.regs.read(3) == 8, "ADD x3 = x1 + x2");
    CHECK(sys.cpu.regs.read(4) == 2, "SUB x4 = x1 - x2");
    
    PASS("RV32I Basic Instructions");
}

// ============================================================================
// Test Load/Store Instructions
// ============================================================================

bool test_load_store() {
    TEST("Load/Store Instructions");
    
    System sys;
    
    // Initialize memory at address 0x100
    sys.memory.write32(0x100, 0xDEADBEEF);
    
    // Test program
    uint32_t program[] = {
        0x10000093,  // addi x1, x0, 0x100   ; x1 = 0x100
        0x0000A103,  // lw x2, 0(x1)         ; x2 = mem[0x100]
        0x0000C183,  // lbu x3, 0(x1)        ; x3 = 0xEF (unsigned)
        0x00008203,  // lb x4, 0(x1)         ; x4 = 0xFFFFFFEF (signed)
        0x00500293,  // addi x5, x0, 5       ; x5 = 5
        0x00512423,  // sw x5, 8(x2)         ; (won't execute properly, just test decode)
        0x00000073,  // ecall
    };
    
    sys.load_program(0, program, 7);
    
    // Step through first few instructions
    sys.step();  // addi
    sys.step();  // lw
    CHECK(sys.cpu.regs.read(2) == 0xDEADBEEF, "LW loads word");
    
    sys.step();  // lbu
    CHECK(sys.cpu.regs.read(3) == 0xEF, "LBU loads unsigned byte");
    
    sys.step();  // lb
    CHECK(sys.cpu.regs.read(4) == 0xFFFFFFEF, "LB loads signed byte");
    
    PASS("Load/Store Instructions");
}

// ============================================================================
// Test Branch Instructions
// ============================================================================

bool test_branches() {
    TEST("Branch Instructions");
    
    System sys;
    
    // Test BEQ taken
    uint32_t program[] = {
        0x00500093,  // addi x1, x0, 5       ; x1 = 5
        0x00500113,  // addi x2, x0, 5       ; x2 = 5
        0x00208463,  // beq x1, x2, 8        ; branch if equal (should branch)
        0x00100193,  // addi x3, x0, 1       ; x3 = 1 (skipped)
        0x00200213,  // addi x4, x0, 2       ; x4 = 2 (target)
        0x00000073,  // ecall
    };
    
    sys.load_program(0, program, 6);
    
    sys.step();  // addi x1
    sys.step();  // addi x2
    auto result = sys.step();  // beq
    
    CHECK(result.branch_taken, "BEQ branch taken when equal");
    CHECK(sys.cpu.pc == 16, "BEQ jumps to correct address");
    
    sys.step();  // addi x4
    CHECK(sys.cpu.regs.read(4) == 2, "Branch target executed");
    CHECK(sys.cpu.regs.read(3) == 0, "Skipped instruction not executed");
    
    PASS("Branch Instructions");
}

// ============================================================================
// Test M Extension (Multiply/Divide)
// ============================================================================

bool test_m_extension() {
    TEST("M Extension (Multiply/Divide)");
    
    System sys;
    
    uint32_t program[] = {
        0x00700093,  // addi x1, x0, 7       ; x1 = 7
        0x00600113,  // addi x2, x0, 6       ; x2 = 6
        0x022081B3,  // mul x3, x1, x2       ; x3 = 42
        0x02208233,  // mul x4, x1, x2       ; x4 = 42 (same)
        0x022092B3,  // mulh x5, x1, x2      ; x5 = 0 (high bits)
        0x0220C333,  // div x6, x1, x2       ; x6 = 1 (7/6)
        0x0220E3B3,  // rem x7, x1, x2       ; x7 = 1 (7%6)
        0x00000073,  // ecall
    };
    
    sys.load_program(0, program, 8);
    sys.run(100);
    
    CHECK(sys.cpu.regs.read(1) == 7, "x1 = 7");
    CHECK(sys.cpu.regs.read(2) == 6, "x2 = 6");
    CHECK(sys.cpu.regs.read(3) == 42, "MUL 7*6 = 42");
    CHECK(sys.cpu.regs.read(6) == 1, "DIV 7/6 = 1");
    CHECK(sys.cpu.regs.read(7) == 1, "REM 7%6 = 1");
    
    PASS("M Extension (Multiply/Divide)");
}

// ============================================================================
// Test C Extension (Compressed)
// ============================================================================

bool test_c_extension() {
    TEST("C Extension (Compressed)");
    
    rv32c::Decoder c_dec;
    
    // Test C.LI decode
    // C.LI rd, imm: 010 | imm[5] | rd | imm[4:0] | 01
    // C.LI a0, 5: 010 | 0 | 01010 | 00101 | 01 = 0x4515
    uint16_t c_li = 0x4515;  // c.li a0, 5
    auto decoded = c_dec.decode(c_li);
    CHECK(decoded.type == rv32c::InstrType::C_LI, "C.LI decoded");
    CHECK(decoded.rd == 10, "C.LI rd = a0");
    CHECK(decoded.imm == 5, "C.LI imm = 5");
    
    std::cout << "  C.LI: " << decoded.mnemonic() << std::endl;
    
    // Test C.ADD decode
    // C.ADD rd, rs2: 100 | 1 | rd | rs2 | 10
    // C.ADD a0, a1: 100 | 1 | 01010 | 01011 | 10 = 0x952E
    uint16_t c_add = 0x952E;
    decoded = c_dec.decode(c_add);
    CHECK(decoded.type == rv32c::InstrType::C_ADD, "C.ADD decoded");
    
    std::cout << "  C.ADD: " << decoded.mnemonic() << std::endl;
    
    PASS("C Extension (Compressed)");
}

// ============================================================================
// Test Zicsr Extension
// ============================================================================

bool test_zicsr() {
    TEST("Zicsr Extension (CSR Instructions)");
    
    System sys;
    
    // CSRRW x1, mstatus, x0 - read mstatus
    // CSRRS x2, mcycle, x0 - read mcycle
    // CSRRWI x3, mscratch, 5 - write immediate
    
    uint32_t program[] = {
        0x300020F3,  // csrrs x1, mstatus, x0    ; read mstatus
        0xB0002173,  // csrrs x2, mcycle, x0     ; read mcycle
        0x3402D1F3,  // csrrwi x3, mscratch, 5   ; write 5 to mscratch
        0x340021F3,  // csrrs x3, mscratch, x0   ; read mscratch
        0x00000073,  // ecall
    };
    
    sys.load_program(0, program, 5);
    
    sys.step();  // csrrs mstatus
    sys.step();  // csrrs mcycle
    sys.step();  // csrrwi mscratch, 5
    sys.step();  // csrrs mscratch
    
    CHECK(sys.cpu.regs.read(3) == 5, "CSRRWI wrote 5 to mscratch");
    
    PASS("Zicsr Extension (CSR Instructions)");
}

// ============================================================================
// Test Disassembly
// ============================================================================

bool test_disassembly() {
    TEST("Disassembly");
    
    System sys;
    
    uint32_t program[] = {
        0x00500093,  // addi x1, x0, 5
        0x022081B3,  // mul x3, x1, x2
        0x300020F3,  // csrrs x1, mstatus, x0
        0x00000073,  // ecall
    };
    
    sys.load_program(0, program, 4);
    
    std::cout << "  " << sys.disasm(0) << std::endl;
    std::cout << "  " << sys.disasm(4) << std::endl;
    std::cout << "  " << sys.disasm(8) << std::endl;
    std::cout << "  " << sys.disasm(12) << std::endl;
    
    CHECK(sys.disasm(0).find("addi") != std::string::npos, "ADDI disassembly");
    CHECK(sys.disasm(4).find("mul") != std::string::npos, "MUL disassembly");
    CHECK(sys.disasm(8).find("csr") != std::string::npos, "CSR disassembly");
    CHECK(sys.disasm(12).find("ecall") != std::string::npos, "ECALL disassembly");
    
    PASS("Disassembly");
}

// ============================================================================
// Test Complete Program
// ============================================================================

bool test_complete_program() {
    TEST("Complete Program (Fibonacci)");
    
    System sys;
    
    // Compute first 10 Fibonacci numbers and store at 0x100
    // Branch encoding: bne x4, x0, offset
    // offset = -24 (0x10 - 0x28 = -0x18 = -24)
    // B-type: imm[12|10:5] rs2 rs1 funct3 imm[4:1|11] opcode
    uint32_t program[] = {
        0x00100093,  // 0x00: addi x1, x0, 1       ; x1 = 1 (fib n-1)
        0x00100113,  // 0x04: addi x2, x0, 1       ; x2 = 1 (fib n)
        0x10000193,  // 0x08: addi x3, x0, 0x100   ; x3 = store address
        0x00A00213,  // 0x0C: addi x4, x0, 10      ; x4 = counter
        
        // Loop starts at 0x10:
        0x0011A023,  // 0x10: sw x1, 0(x3)         ; store fib
        0x002082B3,  // 0x14: add x5, x1, x2       ; x5 = fib n+1
        0x00010093,  // 0x18: addi x1, x2, 0       ; x1 = x2
        0x00028113,  // 0x1C: addi x2, x5, 0       ; x2 = x5
        0x00418193,  // 0x20: addi x3, x3, 4       ; x3 += 4
        0xFFF20213,  // 0x24: addi x4, x4, -1      ; x4--
        0xFE0214E3,  // 0x28: bne x4, x0, -24      ; branch to 0x10
        
        0x00000073,  // 0x2C: ecall
    };
    
    sys.load_program(0, program, 12);
    sys.run(200);
    
    // Check stored Fibonacci numbers
    uint32_t expected[] = {1, 1, 2, 3, 5, 8, 13, 21, 34, 55};
    for (int i = 0; i < 10; i++) {
        uint32_t val = sys.memory.read32(0x100 + i * 4);
        std::cout << "  fib[" << i << "] = " << val << std::endl;
        CHECK(val == expected[i], "Fibonacci value");
    }
    
    PASS("Complete Program (Fibonacci)");
}

// ============================================================================
// Main
// ============================================================================

int main() {
    std::cout << "========================================" << std::endl;
    std::cout << "RISC-V Unified Model Test Suite" << std::endl;
    std::cout << "========================================" << std::endl;
    
    int passed = 0, failed = 0;
    
    #define RUN_TEST(fn) do { if (fn()) passed++; else failed++; } while(0)
    
    RUN_TEST(test_bus_interface);
    RUN_TEST(test_regfile);
    RUN_TEST(test_rv32i_basic);
    RUN_TEST(test_load_store);
    RUN_TEST(test_branches);
    RUN_TEST(test_m_extension);
    RUN_TEST(test_c_extension);
    RUN_TEST(test_zicsr);
    RUN_TEST(test_disassembly);
    RUN_TEST(test_complete_program);
    
    std::cout << "\n========================================" << std::endl;
    std::cout << "Results: " << passed << " passed, " << failed << " failed" << std::endl;
    std::cout << "========================================" << std::endl;
    
    return failed ? 1 : 0;
}
