/*******************************************************************************
 * RISC-V RV32A Atomic Extension Test Suite
 ******************************************************************************/

#include "riscv_rv32a.hpp"
#include "riscv_rv32a_opgen.hpp"
#include "riscv_common.hpp"
#include <iostream>
#include <iomanip>
#include <cassert>
#include <set>

using namespace riscv;
using namespace riscv::rv32a;
namespace opgen = riscv::rv32a::opgen;

#define TEST(name) std::cout << "\n=== " << name << " ===" << std::endl
#define CHECK(cond, msg) do { \
    if (!(cond)) { \
        std::cerr << "FAIL: " << msg << std::endl; \
        return false; \
    } \
} while(0)
#define PASS(msg) std::cout << "PASS: " << msg << std::endl; return true

// ============================================================================
// Decoder Tests
// ============================================================================

bool test_decode_all_types() {
    TEST("Decode All Instruction Types");
    
    Decoder decoder;
    
    // Test each instruction type with known encodings
    struct TestCase {
        uint32_t encoding;
        InstrType expected_type;
        const char* name;
    };
    
    TestCase cases[] = {
        { encode::lr_w(1, 2), InstrType::LR_W, "LR.W" },
        { encode::sc_w(1, 3, 2), InstrType::SC_W, "SC.W" },
        { encode::amoswap_w(1, 3, 2), InstrType::AMOSWAP_W, "AMOSWAP.W" },
        { encode::amoadd_w(1, 3, 2), InstrType::AMOADD_W, "AMOADD.W" },
        { encode::amoxor_w(1, 3, 2), InstrType::AMOXOR_W, "AMOXOR.W" },
        { encode::amoand_w(1, 3, 2), InstrType::AMOAND_W, "AMOAND.W" },
        { encode::amoor_w(1, 3, 2), InstrType::AMOOR_W, "AMOOR.W" },
        { encode::amomin_w(1, 3, 2), InstrType::AMOMIN_W, "AMOMIN.W" },
        { encode::amomax_w(1, 3, 2), InstrType::AMOMAX_W, "AMOMAX.W" },
        { encode::amominu_w(1, 3, 2), InstrType::AMOMINU_W, "AMOMINU.W" },
        { encode::amomaxu_w(1, 3, 2), InstrType::AMOMAXU_W, "AMOMAXU.W" },
    };
    
    for (const auto& tc : cases) {
        auto decoded = decoder.decode(tc.encoding);
        std::cout << "  " << tc.name << ": " << decoded.mnemonic() << std::endl;
        CHECK(decoded.type == tc.expected_type, tc.name);
    }
    
    PASS("All instruction types decoded correctly");
}

bool test_decode_ordering_bits() {
    TEST("Decode Ordering Bits (aq/rl)");
    
    Decoder decoder;
    
    // Test all four ordering combinations
    auto lr_none = decoder.decode(encode::lr_w(1, 2, false, false));
    CHECK(!lr_none.aq && !lr_none.rl, "LR.W no ordering");
    std::cout << "  " << lr_none.mnemonic() << std::endl;
    
    auto lr_rl = decoder.decode(encode::lr_w(1, 2, false, true));
    CHECK(!lr_rl.aq && lr_rl.rl, "LR.W.rl");
    std::cout << "  " << lr_rl.mnemonic() << std::endl;
    
    auto lr_aq = decoder.decode(encode::lr_w(1, 2, true, false));
    CHECK(lr_aq.aq && !lr_aq.rl, "LR.W.aq");
    std::cout << "  " << lr_aq.mnemonic() << std::endl;
    
    auto lr_aqrl = decoder.decode(encode::lr_w(1, 2, true, true));
    CHECK(lr_aqrl.aq && lr_aqrl.rl, "LR.W.aqrl");
    std::cout << "  " << lr_aqrl.mnemonic() << std::endl;
    
    PASS("Ordering bits decoded correctly");
}

bool test_decode_registers() {
    TEST("Decode Register Fields");
    
    Decoder decoder;
    
    // LR.W x10, (x15)
    auto lr = decoder.decode(encode::lr_w(10, 15));
    CHECK(lr.rd == 10, "LR.W rd");
    CHECK(lr.rs1 == 15, "LR.W rs1");
    CHECK(lr.rs2 == 0, "LR.W rs2 (must be 0)");
    
    // SC.W x5, x20, (x25)
    auto sc = decoder.decode(encode::sc_w(5, 20, 25));
    CHECK(sc.rd == 5, "SC.W rd");
    CHECK(sc.rs1 == 25, "SC.W rs1");
    CHECK(sc.rs2 == 20, "SC.W rs2");
    
    // AMOADD.W x1, x2, (x3)
    auto amo = decoder.decode(encode::amoadd_w(1, 2, 3));
    CHECK(amo.rd == 1, "AMOADD.W rd");
    CHECK(amo.rs1 == 3, "AMOADD.W rs1");
    CHECK(amo.rs2 == 2, "AMOADD.W rs2");
    
    PASS("Register fields decoded correctly");
}

bool test_lr_w_rs2_zero() {
    TEST("LR.W Requires rs2 = 0");
    
    Decoder decoder;
    
    // Valid LR.W (rs2 = 0)
    auto valid = decoder.decode(encode::lr_w(1, 2));
    CHECK(valid.type == InstrType::LR_W, "LR.W with rs2=0 is valid");
    
    // Invalid LR.W (rs2 != 0) - manually encode with non-zero rs2
    uint32_t invalid_lr = encode::lr_w(1, 2) | (5 << 20);  // Set rs2 = 5
    auto invalid = decoder.decode(invalid_lr);
    CHECK(invalid.type == InstrType::ILLEGAL, "LR.W with rs2!=0 is illegal");
    
    PASS("LR.W rs2=0 constraint enforced");
}

// ============================================================================
// Executor Tests
// ============================================================================

bool test_lr_sc_basic() {
    TEST("LR.W / SC.W Basic Operation");
    
    SimpleMemory mem(1024);
    RegFile regs;
    Decoder decoder;
    Executor executor;
    ReservationSet reservation;
    
    // Setup: memory[0x100] = 0xDEADBEEF
    mem.write32(0x100, 0xDEADBEEF);
    regs.write(10, 0x100);  // x10 = address
    regs.write(11, 0x12345678);  // x11 = new value
    
    // LR.W x1, (x10) - Load and reserve
    auto lr_instr = decoder.decode(encode::lr_w(1, 10));
    auto lr_result = executor.execute(lr_instr, regs, mem, reservation);
    
    CHECK(lr_result.valid, "LR.W executed");
    CHECK(regs.read(1) == 0xDEADBEEF, "LR.W loaded value");
    CHECK(reservation.has_reservation(), "Reservation set");
    CHECK(reservation.get_address() == 0x100, "Reservation address");
    
    // SC.W x2, x11, (x10) - Store conditional (should succeed)
    auto sc_instr = decoder.decode(encode::sc_w(2, 11, 10));
    auto sc_result = executor.execute(sc_instr, regs, mem, reservation);
    
    CHECK(sc_result.valid, "SC.W executed");
    CHECK(sc_result.sc_success, "SC.W succeeded");
    CHECK(regs.read(2) == 0, "SC.W result = 0 (success)");
    CHECK(mem.read32(0x100) == 0x12345678, "SC.W stored value");
    CHECK(!reservation.has_reservation(), "Reservation cleared");
    
    PASS("LR.W / SC.W basic operation");
}

bool test_sc_failure() {
    TEST("SC.W Failure (No Reservation)");
    
    SimpleMemory mem(1024);
    RegFile regs;
    Decoder decoder;
    Executor executor;
    ReservationSet reservation;
    
    mem.write32(0x100, 0xAAAAAAAA);
    regs.write(10, 0x100);
    regs.write(11, 0xBBBBBBBB);
    
    // SC.W without prior LR.W should fail
    auto sc_instr = decoder.decode(encode::sc_w(1, 11, 10));
    auto result = executor.execute(sc_instr, regs, mem, reservation);
    
    CHECK(result.valid, "SC.W executed");
    CHECK(!result.sc_success, "SC.W failed (no reservation)");
    CHECK(regs.read(1) != 0, "SC.W result != 0 (failure)");
    CHECK(mem.read32(0x100) == 0xAAAAAAAA, "Memory unchanged");
    
    PASS("SC.W failure case");
}

bool test_sc_wrong_address() {
    TEST("SC.W Failure (Wrong Address)");
    
    SimpleMemory mem(1024);
    RegFile regs;
    Decoder decoder;
    Executor executor;
    ReservationSet reservation;
    
    mem.write32(0x100, 0xAAAAAAAA);
    mem.write32(0x200, 0xBBBBBBBB);
    regs.write(10, 0x100);
    regs.write(11, 0x200);
    regs.write(12, 0xCCCCCCCC);
    
    // LR.W on address 0x100
    auto lr_instr = decoder.decode(encode::lr_w(1, 10));
    executor.execute(lr_instr, regs, mem, reservation);
    
    // SC.W on address 0x200 (different from reservation)
    auto sc_instr = decoder.decode(encode::sc_w(2, 12, 11));
    auto result = executor.execute(sc_instr, regs, mem, reservation);
    
    CHECK(!result.sc_success, "SC.W failed (wrong address)");
    CHECK(regs.read(2) != 0, "SC.W result != 0");
    CHECK(mem.read32(0x200) == 0xBBBBBBBB, "Memory unchanged");
    
    PASS("SC.W wrong address case");
}

bool test_amoswap() {
    TEST("AMOSWAP.W");
    
    SimpleMemory mem(1024);
    RegFile regs;
    Decoder decoder;
    Executor executor;
    ReservationSet reservation;
    
    mem.write32(0x100, 0x11111111);
    regs.write(10, 0x100);
    regs.write(11, 0x22222222);
    
    auto instr = decoder.decode(encode::amoswap_w(1, 11, 10));
    auto result = executor.execute(instr, regs, mem, reservation);
    
    CHECK(result.valid, "AMOSWAP.W executed");
    CHECK(regs.read(1) == 0x11111111, "rd = old value");
    CHECK(mem.read32(0x100) == 0x22222222, "mem = new value");
    
    PASS("AMOSWAP.W");
}

bool test_amoadd() {
    TEST("AMOADD.W");
    
    SimpleMemory mem(1024);
    RegFile regs;
    Decoder decoder;
    Executor executor;
    ReservationSet reservation;
    
    mem.write32(0x100, 100);
    regs.write(10, 0x100);
    regs.write(11, 50);
    
    auto instr = decoder.decode(encode::amoadd_w(1, 11, 10));
    auto result = executor.execute(instr, regs, mem, reservation);
    
    CHECK(result.valid, "AMOADD.W executed");
    CHECK(regs.read(1) == 100, "rd = old value");
    CHECK(mem.read32(0x100) == 150, "mem = old + rs2");
    
    PASS("AMOADD.W");
}

bool test_amoxor() {
    TEST("AMOXOR.W");
    
    SimpleMemory mem(1024);
    RegFile regs;
    Decoder decoder;
    Executor executor;
    ReservationSet reservation;
    
    mem.write32(0x100, 0xFF00FF00);
    regs.write(10, 0x100);
    regs.write(11, 0x0F0F0F0F);
    
    auto instr = decoder.decode(encode::amoxor_w(1, 11, 10));
    auto result = executor.execute(instr, regs, mem, reservation);
    
    CHECK(result.valid, "AMOXOR.W executed");
    CHECK(regs.read(1) == 0xFF00FF00, "rd = old value");
    CHECK(mem.read32(0x100) == (0xFF00FF00 ^ 0x0F0F0F0F), "mem = old ^ rs2");
    
    PASS("AMOXOR.W");
}

bool test_amoand() {
    TEST("AMOAND.W");
    
    SimpleMemory mem(1024);
    RegFile regs;
    Decoder decoder;
    Executor executor;
    ReservationSet reservation;
    
    mem.write32(0x100, 0xFFFF0000);
    regs.write(10, 0x100);
    regs.write(11, 0x0000FFFF);
    
    auto instr = decoder.decode(encode::amoand_w(1, 11, 10));
    auto result = executor.execute(instr, regs, mem, reservation);
    
    CHECK(result.valid, "AMOAND.W executed");
    CHECK(regs.read(1) == 0xFFFF0000, "rd = old value");
    CHECK(mem.read32(0x100) == 0x00000000, "mem = old & rs2");
    
    PASS("AMOAND.W");
}

bool test_amoor() {
    TEST("AMOOR.W");
    
    SimpleMemory mem(1024);
    RegFile regs;
    Decoder decoder;
    Executor executor;
    ReservationSet reservation;
    
    mem.write32(0x100, 0xF0F0F0F0);
    regs.write(10, 0x100);
    regs.write(11, 0x0F0F0F0F);
    
    auto instr = decoder.decode(encode::amoor_w(1, 11, 10));
    auto result = executor.execute(instr, regs, mem, reservation);
    
    CHECK(result.valid, "AMOOR.W executed");
    CHECK(regs.read(1) == 0xF0F0F0F0, "rd = old value");
    CHECK(mem.read32(0x100) == 0xFFFFFFFF, "mem = old | rs2");
    
    PASS("AMOOR.W");
}

bool test_amomin_signed() {
    TEST("AMOMIN.W (Signed)");
    
    SimpleMemory mem(1024);
    RegFile regs;
    Decoder decoder;
    Executor executor;
    ReservationSet reservation;
    
    // Test with negative number (should be min)
    mem.write32(0x100, static_cast<uint32_t>(-10));  // -10
    regs.write(10, 0x100);
    regs.write(11, 5);  // 5
    
    auto instr = decoder.decode(encode::amomin_w(1, 11, 10));
    auto result = executor.execute(instr, regs, mem, reservation);
    
    CHECK(result.valid, "AMOMIN.W executed");
    CHECK(regs.read(1) == static_cast<uint32_t>(-10), "rd = old value");
    CHECK(static_cast<int32_t>(mem.read32(0x100)) == -10, "mem = min(-10, 5) = -10");
    
    // Test with positive numbers
    mem.write32(0x100, 20);
    regs.write(11, 10);
    
    auto instr2 = decoder.decode(encode::amomin_w(2, 11, 10));
    executor.execute(instr2, regs, mem, reservation);
    
    CHECK(mem.read32(0x100) == 10, "mem = min(20, 10) = 10");
    
    PASS("AMOMIN.W (Signed)");
}

bool test_amomax_signed() {
    TEST("AMOMAX.W (Signed)");
    
    SimpleMemory mem(1024);
    RegFile regs;
    Decoder decoder;
    Executor executor;
    ReservationSet reservation;
    
    mem.write32(0x100, static_cast<uint32_t>(-10));
    regs.write(10, 0x100);
    regs.write(11, 5);
    
    auto instr = decoder.decode(encode::amomax_w(1, 11, 10));
    auto result = executor.execute(instr, regs, mem, reservation);
    
    CHECK(result.valid, "AMOMAX.W executed");
    CHECK(mem.read32(0x100) == 5, "mem = max(-10, 5) = 5");
    
    PASS("AMOMAX.W (Signed)");
}

bool test_amominu_unsigned() {
    TEST("AMOMINU.W (Unsigned)");
    
    SimpleMemory mem(1024);
    RegFile regs;
    Decoder decoder;
    Executor executor;
    ReservationSet reservation;
    
    // 0xFFFFFFFF is max unsigned, -1 signed
    mem.write32(0x100, 0xFFFFFFFF);
    regs.write(10, 0x100);
    regs.write(11, 5);
    
    auto instr = decoder.decode(encode::amominu_w(1, 11, 10));
    auto result = executor.execute(instr, regs, mem, reservation);
    
    CHECK(result.valid, "AMOMINU.W executed");
    CHECK(mem.read32(0x100) == 5, "mem = minu(0xFFFFFFFF, 5) = 5");
    
    PASS("AMOMINU.W (Unsigned)");
}

bool test_amomaxu_unsigned() {
    TEST("AMOMAXU.W (Unsigned)");
    
    SimpleMemory mem(1024);
    RegFile regs;
    Decoder decoder;
    Executor executor;
    ReservationSet reservation;
    
    mem.write32(0x100, 0xFFFFFFFF);
    regs.write(10, 0x100);
    regs.write(11, 5);
    
    auto instr = decoder.decode(encode::amomaxu_w(1, 11, 10));
    auto result = executor.execute(instr, regs, mem, reservation);
    
    CHECK(result.valid, "AMOMAXU.W executed");
    CHECK(mem.read32(0x100) == 0xFFFFFFFF, "mem = maxu(0xFFFFFFFF, 5) = 0xFFFFFFFF");
    
    PASS("AMOMAXU.W (Unsigned)");
}

bool test_misaligned_access() {
    TEST("Misaligned Access Detection");
    
    SimpleMemory mem(1024);
    RegFile regs;
    Decoder decoder;
    Executor executor;
    ReservationSet reservation;
    
    regs.write(10, 0x101);  // Misaligned address
    
    auto instr = decoder.decode(encode::lr_w(1, 10));
    auto result = executor.execute(instr, regs, mem, reservation);
    
    CHECK(!result.valid, "Misaligned access rejected");
    CHECK(result.error.find("Misaligned") != std::string::npos, "Error mentions misalignment");
    
    PASS("Misaligned access detection");
}

// ============================================================================
// Opcode Generator Tests
// ============================================================================

bool test_opgen_all_types() {
    TEST("Opcode Generator - All Types");
    
    opgen::OpcodeGenerator gen(12345);
    Decoder decoder;
    
    for (int i = 0; i < static_cast<int>(opgen::InstrType::COUNT); i++) {
        auto type = static_cast<opgen::InstrType>(i);
        uint32_t opcode = gen.generate(type);
        auto decoded = decoder.decode(opcode);
        
        std::cout << "  " << std::setw(12) << opgen::OpcodeGenerator::instr_name(type) 
                  << ": 0x" << std::hex << std::setfill('0') << std::setw(8) << opcode
                  << std::dec << std::setfill(' ')
                  << " -> " << decoded.mnemonic() << std::endl;
        
        CHECK(decoded.type != InstrType::ILLEGAL, opgen::OpcodeGenerator::instr_name(type));
    }
    
    PASS("All generated types are valid");
}

bool test_opgen_random() {
    TEST("Opcode Generator - Random Generation");
    
    opgen::OpcodeGenerator gen(12345);
    Decoder decoder;
    
    int valid = 0, invalid = 0;
    std::set<std::string> seen;
    
    for (int i = 0; i < 1000; i++) {
        uint32_t opcode = gen.generate_random();
        auto decoded = decoder.decode(opcode);
        
        if (decoded.type != InstrType::ILLEGAL) {
            valid++;
            std::string mnem = decoded.mnemonic();
            // Extract base instruction name (before space and before ordering suffix)
            size_t space = mnem.find(' ');
            std::string base = (space != std::string::npos) ? mnem.substr(0, space) : mnem;
            // Remove ordering suffixes
            size_t dot = base.rfind(".aq");
            if (dot != std::string::npos && dot > 3) base = base.substr(0, dot);
            dot = base.rfind(".rl");
            if (dot != std::string::npos && dot > 3) base = base.substr(0, dot);
            seen.insert(base);
        } else {
            invalid++;
        }
    }
    
    std::cout << "  Valid: " << valid << ", Invalid: " << invalid << std::endl;
    std::cout << "  Types seen (" << seen.size() << "): ";
    for (const auto& t : seen) std::cout << t << " ";
    std::cout << std::endl;
    
    CHECK(invalid == 0, "All random opcodes are valid");
    CHECK(seen.size() == 11, "All 11 instruction types generated");
    
    PASS("Random generation");
}

bool test_opgen_ordering() {
    TEST("Opcode Generator - Ordering Bits");
    
    opgen::OpcodeGenerator gen(12345);
    Decoder decoder;
    
    int count_none = 0, count_rl = 0, count_aq = 0, count_aqrl = 0;
    
    for (int i = 0; i < 1000; i++) {
        uint32_t opcode = gen.generate_random();
        auto decoded = decoder.decode(opcode);
        
        if (!decoded.aq && !decoded.rl) count_none++;
        else if (!decoded.aq && decoded.rl) count_rl++;
        else if (decoded.aq && !decoded.rl) count_aq++;
        else count_aqrl++;
    }
    
    std::cout << "  None: " << count_none << ", RL: " << count_rl 
              << ", AQ: " << count_aq << ", AQRL: " << count_aqrl << std::endl;
    
    // All orderings should be represented
    CHECK(count_none > 0 && count_rl > 0 && count_aq > 0 && count_aqrl > 0,
          "All ordering combinations generated");
    
    PASS("Ordering bits");
}

bool test_opgen_categories() {
    TEST("Opcode Generator - Category Methods");
    
    opgen::OpcodeGenerator gen(12345);
    Decoder decoder;
    
    std::cout << "  AMO (non-LR/SC):" << std::endl;
    for (int i = 0; i < 5; i++) {
        auto decoded = decoder.decode(gen.generate_amo());
        std::cout << "    " << decoded.mnemonic() << std::endl;
        CHECK(decoded.type != InstrType::LR_W && decoded.type != InstrType::SC_W,
              "generate_amo() excludes LR/SC");
    }
    
    std::cout << "  Arithmetic AMO:" << std::endl;
    for (int i = 0; i < 5; i++) {
        auto decoded = decoder.decode(gen.generate_amo_arithmetic());
        std::cout << "    " << decoded.mnemonic() << std::endl;
    }
    
    std::cout << "  Logical AMO:" << std::endl;
    for (int i = 0; i < 5; i++) {
        auto decoded = decoder.decode(gen.generate_amo_logical());
        std::cout << "    " << decoded.mnemonic() << std::endl;
    }
    
    std::cout << "  Acquire:" << std::endl;
    for (int i = 0; i < 3; i++) {
        auto decoded = decoder.decode(gen.generate_acquire());
        std::cout << "    " << decoded.mnemonic() << std::endl;
        CHECK(decoded.aq, "Acquire has aq bit");
    }
    
    std::cout << "  Release:" << std::endl;
    for (int i = 0; i < 3; i++) {
        auto decoded = decoder.decode(gen.generate_release());
        std::cout << "    " << decoded.mnemonic() << std::endl;
        CHECK(decoded.rl, "Release has rl bit");
    }
    
    PASS("Category methods");
}

// ============================================================================
// Main
// ============================================================================

int main() {
    std::cout << "========================================" << std::endl;
    std::cout << "RV32A Atomic Extension Test Suite" << std::endl;
    std::cout << "========================================" << std::endl;
    
    int passed = 0, failed = 0;
    
    #define RUN_TEST(fn) do { if (fn()) passed++; else failed++; } while(0)
    
    // Decoder tests
    RUN_TEST(test_decode_all_types);
    RUN_TEST(test_decode_ordering_bits);
    RUN_TEST(test_decode_registers);
    RUN_TEST(test_lr_w_rs2_zero);
    
    // Executor tests
    RUN_TEST(test_lr_sc_basic);
    RUN_TEST(test_sc_failure);
    RUN_TEST(test_sc_wrong_address);
    RUN_TEST(test_amoswap);
    RUN_TEST(test_amoadd);
    RUN_TEST(test_amoxor);
    RUN_TEST(test_amoand);
    RUN_TEST(test_amoor);
    RUN_TEST(test_amomin_signed);
    RUN_TEST(test_amomax_signed);
    RUN_TEST(test_amominu_unsigned);
    RUN_TEST(test_amomaxu_unsigned);
    RUN_TEST(test_misaligned_access);
    
    // Opcode generator tests
    RUN_TEST(test_opgen_all_types);
    RUN_TEST(test_opgen_random);
    RUN_TEST(test_opgen_ordering);
    RUN_TEST(test_opgen_categories);
    
    std::cout << "\n========================================" << std::endl;
    std::cout << "Results: " << passed << " passed, " << failed << " failed" << std::endl;
    std::cout << "========================================" << std::endl;
    
    return failed ? 1 : 0;
}
