/*******************************************************************************
 * RISC-V Zifencei, Zicond, Zba, Zbb, Zbs Extensions Test Suite
 ******************************************************************************/

#include "riscv_zifencei.hpp"
#include "riscv_zifencei_opgen.hpp"
#include "riscv_zicond.hpp"
#include "riscv_zicond_opgen.hpp"
#include "riscv_zba.hpp"
#include "riscv_zba_opgen.hpp"
#include "riscv_zbb.hpp"
#include "riscv_zbb_opgen.hpp"
#include "riscv_zbs.hpp"
#include "riscv_zbs_opgen.hpp"
#include "riscv_common.hpp"
#include <iostream>
#include <iomanip>
#include <cassert>
#include <set>

using namespace riscv;

#define TEST(name) std::cout << "\n=== " << name << " ===" << std::endl
#define CHECK(cond, msg) do { \
    if (!(cond)) { \
        std::cerr << "FAIL: " << msg << std::endl; \
        return false; \
    } \
} while(0)
#define PASS(msg) std::cout << "PASS: " << msg << std::endl; return true

// ============================================================================
// Zifencei Tests
// ============================================================================

bool test_zifencei_decode() {
    TEST("Zifencei: Decode FENCE.I");
    
    zifencei::Decoder decoder;
    
    auto instr = decoder.decode(zifencei::encode::fence_i());
    CHECK(instr.type == zifencei::InstrType::FENCE_I, "FENCE.I decoded");
    std::cout << "  " << instr.mnemonic() << std::endl;
    
    PASS("Zifencei decode");
}

bool test_zifencei_execute() {
    TEST("Zifencei: Execute FENCE.I");
    
    zifencei::Decoder decoder;
    zifencei::Executor executor;
    
    static bool callback_invoked = false;
    executor.set_fence_callback([]() { callback_invoked = true; });
    
    auto instr = decoder.decode(zifencei::encode::fence_i());
    auto result = executor.execute(instr);
    
    CHECK(result.valid, "FENCE.I executed");
    CHECK(result.fence_executed, "Fence flag set");
    CHECK(callback_invoked, "Callback invoked");
    
    PASS("Zifencei execute");
}

// ============================================================================
// Zicond Tests
// ============================================================================

bool test_zicond_decode() {
    TEST("Zicond: Decode");
    
    zicond::Decoder decoder;
    
    auto eqz = decoder.decode(zicond::encode::czero_eqz(1, 2, 3));
    CHECK(eqz.type == zicond::InstrType::CZERO_EQZ, "CZERO.EQZ decoded");
    std::cout << "  " << eqz.mnemonic() << std::endl;
    
    auto nez = decoder.decode(zicond::encode::czero_nez(4, 5, 6));
    CHECK(nez.type == zicond::InstrType::CZERO_NEZ, "CZERO.NEZ decoded");
    std::cout << "  " << nez.mnemonic() << std::endl;
    
    PASS("Zicond decode");
}

bool test_zicond_execute() {
    TEST("Zicond: Execute");
    
    RegFile regs;
    zicond::Decoder decoder;
    zicond::Executor executor;
    
    // CZERO.EQZ: rd = (rs2 == 0) ? 0 : rs1
    regs.write(1, 0x12345678);  // rs1
    regs.write(2, 0);            // rs2 == 0
    auto eqz1 = decoder.decode(zicond::encode::czero_eqz(3, 1, 2));
    executor.execute(eqz1, regs);
    CHECK(regs.read(3) == 0, "CZERO.EQZ: rs2==0 -> 0");
    
    regs.write(2, 1);            // rs2 != 0
    auto eqz2 = decoder.decode(zicond::encode::czero_eqz(4, 1, 2));
    executor.execute(eqz2, regs);
    CHECK(regs.read(4) == 0x12345678, "CZERO.EQZ: rs2!=0 -> rs1");
    
    // CZERO.NEZ: rd = (rs2 != 0) ? 0 : rs1
    regs.write(2, 0);
    auto nez1 = decoder.decode(zicond::encode::czero_nez(5, 1, 2));
    executor.execute(nez1, regs);
    CHECK(regs.read(5) == 0x12345678, "CZERO.NEZ: rs2==0 -> rs1");
    
    regs.write(2, 1);
    auto nez2 = decoder.decode(zicond::encode::czero_nez(6, 1, 2));
    executor.execute(nez2, regs);
    CHECK(regs.read(6) == 0, "CZERO.NEZ: rs2!=0 -> 0");
    
    PASS("Zicond execute");
}

bool test_zicond_conditional_select() {
    TEST("Zicond: Conditional Select Pattern");
    
    // Pattern: rd = (cond) ? a : b
    // CZERO.EQZ t0, a, cond   # t0 = (cond == 0) ? 0 : a
    // CZERO.NEZ t1, b, cond   # t1 = (cond != 0) ? 0 : b
    // OR rd, t0, t1           # rd = t0 | t1
    
    RegFile regs;
    zicond::Decoder decoder;
    zicond::Executor executor;
    
    uint32_t a = 100, b = 200;
    
    // Test cond = true (non-zero)
    regs.write(10, a);
    regs.write(11, b);
    regs.write(12, 1);  // cond = true
    
    executor.execute(decoder.decode(zicond::encode::czero_eqz(13, 10, 12)), regs);
    executor.execute(decoder.decode(zicond::encode::czero_nez(14, 11, 12)), regs);
    uint32_t result = regs.read(13) | regs.read(14);
    CHECK(result == a, "cond=true -> a");
    
    // Test cond = false (zero)
    regs.write(12, 0);  // cond = false
    executor.execute(decoder.decode(zicond::encode::czero_eqz(13, 10, 12)), regs);
    executor.execute(decoder.decode(zicond::encode::czero_nez(14, 11, 12)), regs);
    result = regs.read(13) | regs.read(14);
    CHECK(result == b, "cond=false -> b");
    
    PASS("Conditional select pattern");
}

// ============================================================================
// Zba Tests
// ============================================================================

bool test_zba_decode() {
    TEST("Zba: Decode");
    
    zba::Decoder decoder;
    
    auto sh1 = decoder.decode(zba::encode::sh1add(1, 2, 3));
    CHECK(sh1.type == zba::InstrType::SH1ADD, "SH1ADD decoded");
    std::cout << "  " << sh1.mnemonic() << std::endl;
    
    auto sh2 = decoder.decode(zba::encode::sh2add(4, 5, 6));
    CHECK(sh2.type == zba::InstrType::SH2ADD, "SH2ADD decoded");
    std::cout << "  " << sh2.mnemonic() << std::endl;
    
    auto sh3 = decoder.decode(zba::encode::sh3add(7, 8, 9));
    CHECK(sh3.type == zba::InstrType::SH3ADD, "SH3ADD decoded");
    std::cout << "  " << sh3.mnemonic() << std::endl;
    
    PASS("Zba decode");
}

bool test_zba_execute() {
    TEST("Zba: Execute");
    
    RegFile regs;
    zba::Decoder decoder;
    zba::Executor executor;
    
    // SH1ADD: rd = (rs1 << 1) + rs2
    regs.write(1, 10);
    regs.write(2, 100);
    executor.execute(decoder.decode(zba::encode::sh1add(3, 1, 2)), regs);
    CHECK(regs.read(3) == (10 << 1) + 100, "SH1ADD: 10*2 + 100 = 120");
    
    // SH2ADD: rd = (rs1 << 2) + rs2
    regs.write(1, 5);
    regs.write(2, 0x1000);
    executor.execute(decoder.decode(zba::encode::sh2add(4, 1, 2)), regs);
    CHECK(regs.read(4) == (5 << 2) + 0x1000, "SH2ADD: 5*4 + 0x1000");
    
    // SH3ADD: rd = (rs1 << 3) + rs2
    regs.write(1, 3);
    regs.write(2, 0x2000);
    executor.execute(decoder.decode(zba::encode::sh3add(5, 1, 2)), regs);
    CHECK(regs.read(5) == (3 << 3) + 0x2000, "SH3ADD: 3*8 + 0x2000");
    
    PASS("Zba execute");
}

// ============================================================================
// Zbb Tests
// ============================================================================

bool test_zbb_decode() {
    TEST("Zbb: Decode All Types");
    
    zbb::Decoder decoder;
    
    struct TestCase {
        uint32_t encoding;
        zbb::InstrType expected;
        const char* name;
    };
    
    TestCase cases[] = {
        { zbb::encode::andn(1, 2, 3), zbb::InstrType::ANDN, "ANDN" },
        { zbb::encode::orn(1, 2, 3), zbb::InstrType::ORN, "ORN" },
        { zbb::encode::xnor(1, 2, 3), zbb::InstrType::XNOR, "XNOR" },
        { zbb::encode::clz(1, 2), zbb::InstrType::CLZ, "CLZ" },
        { zbb::encode::ctz(1, 2), zbb::InstrType::CTZ, "CTZ" },
        { zbb::encode::cpop(1, 2), zbb::InstrType::CPOP, "CPOP" },
        { zbb::encode::min(1, 2, 3), zbb::InstrType::MIN, "MIN" },
        { zbb::encode::minu(1, 2, 3), zbb::InstrType::MINU, "MINU" },
        { zbb::encode::max(1, 2, 3), zbb::InstrType::MAX, "MAX" },
        { zbb::encode::maxu(1, 2, 3), zbb::InstrType::MAXU, "MAXU" },
        { zbb::encode::sext_b(1, 2), zbb::InstrType::SEXT_B, "SEXT.B" },
        { zbb::encode::sext_h(1, 2), zbb::InstrType::SEXT_H, "SEXT.H" },
        { zbb::encode::zext_h(1, 2), zbb::InstrType::ZEXT_H, "ZEXT.H" },
        { zbb::encode::rol(1, 2, 3), zbb::InstrType::ROL, "ROL" },
        { zbb::encode::ror(1, 2, 3), zbb::InstrType::ROR, "ROR" },
        { zbb::encode::rori(1, 2, 5), zbb::InstrType::RORI, "RORI" },
        { zbb::encode::orc_b(1, 2), zbb::InstrType::ORC_B, "ORC.B" },
        { zbb::encode::rev8(1, 2), zbb::InstrType::REV8, "REV8" },
    };
    
    for (const auto& tc : cases) {
        auto decoded = decoder.decode(tc.encoding);
        std::cout << "  " << std::setw(8) << tc.name << ": " << decoded.mnemonic() << std::endl;
        CHECK(decoded.type == tc.expected, tc.name);
    }
    
    PASS("Zbb decode all types");
}

bool test_zbb_execute() {
    TEST("Zbb: Execute");
    
    RegFile regs;
    zbb::Decoder decoder;
    zbb::Executor executor;
    
    // ANDN: rd = rs1 & ~rs2
    regs.write(1, 0xFF);
    regs.write(2, 0x0F);
    executor.execute(decoder.decode(zbb::encode::andn(3, 1, 2)), regs);
    CHECK(regs.read(3) == 0xF0, "ANDN: 0xFF & ~0x0F = 0xF0");
    
    // CLZ
    regs.write(1, 0x00010000);
    executor.execute(decoder.decode(zbb::encode::clz(3, 1)), regs);
    CHECK(regs.read(3) == 15, "CLZ: 0x00010000 -> 15");
    
    regs.write(1, 0);
    executor.execute(decoder.decode(zbb::encode::clz(3, 1)), regs);
    CHECK(regs.read(3) == 32, "CLZ: 0 -> 32");
    
    // CTZ
    regs.write(1, 0x00000100);
    executor.execute(decoder.decode(zbb::encode::ctz(3, 1)), regs);
    CHECK(regs.read(3) == 8, "CTZ: 0x00000100 -> 8");
    
    // CPOP
    regs.write(1, 0x12345678);
    executor.execute(decoder.decode(zbb::encode::cpop(3, 1)), regs);
    CHECK(regs.read(3) == 13, "CPOP: 0x12345678 -> 13 bits");
    
    // MIN/MAX signed
    regs.write(1, static_cast<uint32_t>(-10));
    regs.write(2, 5);
    executor.execute(decoder.decode(zbb::encode::min(3, 1, 2)), regs);
    CHECK(static_cast<int32_t>(regs.read(3)) == -10, "MIN: min(-10, 5) = -10");
    
    executor.execute(decoder.decode(zbb::encode::max(4, 1, 2)), regs);
    CHECK(static_cast<int32_t>(regs.read(4)) == 5, "MAX: max(-10, 5) = 5");
    
    // MINU/MAXU unsigned
    executor.execute(decoder.decode(zbb::encode::minu(5, 1, 2)), regs);
    CHECK(regs.read(5) == 5, "MINU: 5 < 0xFFFFFFF6");
    
    executor.execute(decoder.decode(zbb::encode::maxu(6, 1, 2)), regs);
    CHECK(regs.read(6) == static_cast<uint32_t>(-10), "MAXU: 0xFFFFFFF6 > 5");
    
    // SEXT.B
    regs.write(1, 0x80);  // -128 as byte
    executor.execute(decoder.decode(zbb::encode::sext_b(3, 1)), regs);
    CHECK(regs.read(3) == 0xFFFFFF80, "SEXT.B: 0x80 -> 0xFFFFFF80");
    
    // SEXT.H
    regs.write(1, 0x8000);  // -32768 as halfword
    executor.execute(decoder.decode(zbb::encode::sext_h(3, 1)), regs);
    CHECK(regs.read(3) == 0xFFFF8000, "SEXT.H: 0x8000 -> 0xFFFF8000");
    
    // ZEXT.H
    regs.write(1, 0xFFFF1234);
    executor.execute(decoder.decode(zbb::encode::zext_h(3, 1)), regs);
    CHECK(regs.read(3) == 0x1234, "ZEXT.H: 0xFFFF1234 -> 0x1234");
    
    // ROL
    regs.write(1, 0x80000001);
    regs.write(2, 4);
    executor.execute(decoder.decode(zbb::encode::rol(3, 1, 2)), regs);
    CHECK(regs.read(3) == 0x00000018, "ROL: rotate left by 4");
    
    // ROR
    regs.write(1, 0x80000001);
    regs.write(2, 4);
    executor.execute(decoder.decode(zbb::encode::ror(3, 1, 2)), regs);
    CHECK(regs.read(3) == 0x18000000, "ROR: rotate right by 4");
    
    // ORC.B
    regs.write(1, 0x01000200);
    executor.execute(decoder.decode(zbb::encode::orc_b(3, 1)), regs);
    CHECK(regs.read(3) == 0xFF00FF00, "ORC.B: set bytes with any bit");
    
    // REV8
    regs.write(1, 0x12345678);
    executor.execute(decoder.decode(zbb::encode::rev8(3, 1)), regs);
    CHECK(regs.read(3) == 0x78563412, "REV8: byte reverse");
    
    PASS("Zbb execute");
}

// ============================================================================
// Zbs Tests
// ============================================================================

bool test_zbs_decode() {
    TEST("Zbs: Decode All Types");
    
    zbs::Decoder decoder;
    
    struct TestCase {
        uint32_t encoding;
        zbs::InstrType expected;
        const char* name;
    };
    
    TestCase cases[] = {
        { zbs::encode::bset(1, 2, 3), zbs::InstrType::BSET, "BSET" },
        { zbs::encode::bseti(1, 2, 5), zbs::InstrType::BSETI, "BSETI" },
        { zbs::encode::bclr(1, 2, 3), zbs::InstrType::BCLR, "BCLR" },
        { zbs::encode::bclri(1, 2, 5), zbs::InstrType::BCLRI, "BCLRI" },
        { zbs::encode::binv(1, 2, 3), zbs::InstrType::BINV, "BINV" },
        { zbs::encode::binvi(1, 2, 5), zbs::InstrType::BINVI, "BINVI" },
        { zbs::encode::bext(1, 2, 3), zbs::InstrType::BEXT, "BEXT" },
        { zbs::encode::bexti(1, 2, 5), zbs::InstrType::BEXTI, "BEXTI" },
    };
    
    for (const auto& tc : cases) {
        auto decoded = decoder.decode(tc.encoding);
        std::cout << "  " << std::setw(6) << tc.name << ": " << decoded.mnemonic() << std::endl;
        CHECK(decoded.type == tc.expected, tc.name);
    }
    
    PASS("Zbs decode all types");
}

bool test_zbs_execute() {
    TEST("Zbs: Execute");
    
    RegFile regs;
    zbs::Decoder decoder;
    zbs::Executor executor;
    
    // BSET: rd = rs1 | (1 << rs2)
    regs.write(1, 0x00000000);
    regs.write(2, 5);
    executor.execute(decoder.decode(zbs::encode::bset(3, 1, 2)), regs);
    CHECK(regs.read(3) == (1 << 5), "BSET: set bit 5");
    
    // BSETI: immediate
    regs.write(1, 0xFF00);
    executor.execute(decoder.decode(zbs::encode::bseti(3, 1, 0)), regs);
    CHECK(regs.read(3) == 0xFF01, "BSETI: set bit 0");
    
    // BCLR: rd = rs1 & ~(1 << rs2)
    regs.write(1, 0xFFFFFFFF);
    regs.write(2, 16);
    executor.execute(decoder.decode(zbs::encode::bclr(3, 1, 2)), regs);
    CHECK(regs.read(3) == 0xFFFEFFFF, "BCLR: clear bit 16");
    
    // BCLRI: immediate
    regs.write(1, 0xFF);
    executor.execute(decoder.decode(zbs::encode::bclri(3, 1, 7)), regs);
    CHECK(regs.read(3) == 0x7F, "BCLRI: clear bit 7");
    
    // BINV: rd = rs1 ^ (1 << rs2)
    regs.write(1, 0x00);
    regs.write(2, 3);
    executor.execute(decoder.decode(zbs::encode::binv(3, 1, 2)), regs);
    CHECK(regs.read(3) == 0x08, "BINV: invert bit 3 (0->1)");
    
    regs.write(1, 0x08);
    executor.execute(decoder.decode(zbs::encode::binv(3, 1, 2)), regs);
    CHECK(regs.read(3) == 0x00, "BINV: invert bit 3 (1->0)");
    
    // BEXT: rd = (rs1 >> rs2) & 1
    regs.write(1, 0x80);
    regs.write(2, 7);
    executor.execute(decoder.decode(zbs::encode::bext(3, 1, 2)), regs);
    CHECK(regs.read(3) == 1, "BEXT: extract bit 7 = 1");
    
    regs.write(2, 6);
    executor.execute(decoder.decode(zbs::encode::bext(3, 1, 2)), regs);
    CHECK(regs.read(3) == 0, "BEXT: extract bit 6 = 0");
    
    // BEXTI: immediate
    regs.write(1, 0x12345678);
    executor.execute(decoder.decode(zbs::encode::bexti(3, 1, 4)), regs);
    CHECK(regs.read(3) == 1, "BEXTI: extract bit 4 from 0x12345678");
    
    PASS("Zbs execute");
}

// ============================================================================
// Opcode Generator Tests
// ============================================================================

bool test_opgen_all() {
    TEST("Opcode Generators: All Extensions");
    
    // Zicond
    {
        zicond::opgen::OpcodeGenerator gen(12345);
        zicond::Decoder decoder;
        int valid = 0;
        for (int i = 0; i < 100; i++) {
            if (decoder.decode(gen.generate_random()).type != zicond::InstrType::ILLEGAL)
                valid++;
        }
        CHECK(valid == 100, "Zicond: 100% valid");
        std::cout << "  Zicond: " << valid << "/100 valid" << std::endl;
    }
    
    // Zba
    {
        zba::opgen::OpcodeGenerator gen(12345);
        zba::Decoder decoder;
        int valid = 0;
        for (int i = 0; i < 100; i++) {
            if (decoder.decode(gen.generate_random()).type != zba::InstrType::ILLEGAL)
                valid++;
        }
        CHECK(valid == 100, "Zba: 100% valid");
        std::cout << "  Zba: " << valid << "/100 valid" << std::endl;
    }
    
    // Zbb
    {
        zbb::opgen::OpcodeGenerator gen(12345);
        zbb::Decoder decoder;
        int valid = 0;
        std::set<std::string> seen;
        for (int i = 0; i < 500; i++) {
            auto decoded = decoder.decode(gen.generate_random());
            if (decoded.type != zbb::InstrType::ILLEGAL) {
                valid++;
                std::string m = decoded.mnemonic();
                size_t sp = m.find(' ');
                if (sp != std::string::npos) seen.insert(m.substr(0, sp));
            }
        }
        CHECK(valid == 500, "Zbb: 100% valid");
        std::cout << "  Zbb: " << valid << "/500 valid, " << seen.size() << " types" << std::endl;
    }
    
    // Zbs
    {
        zbs::opgen::OpcodeGenerator gen(12345);
        zbs::Decoder decoder;
        int valid = 0;
        for (int i = 0; i < 100; i++) {
            if (decoder.decode(gen.generate_random()).type != zbs::InstrType::ILLEGAL)
                valid++;
        }
        CHECK(valid == 100, "Zbs: 100% valid");
        std::cout << "  Zbs: " << valid << "/100 valid" << std::endl;
    }
    
    PASS("All opcode generators");
}

// ============================================================================
// Main
// ============================================================================

int main() {
    std::cout << "========================================" << std::endl;
    std::cout << "Zifencei/Zicond/Zba/Zbb/Zbs Test Suite" << std::endl;
    std::cout << "========================================" << std::endl;
    
    int passed = 0, failed = 0;
    
    #define RUN_TEST(fn) do { if (fn()) passed++; else failed++; } while(0)
    
    // Zifencei
    RUN_TEST(test_zifencei_decode);
    RUN_TEST(test_zifencei_execute);
    
    // Zicond
    RUN_TEST(test_zicond_decode);
    RUN_TEST(test_zicond_execute);
    RUN_TEST(test_zicond_conditional_select);
    
    // Zba
    RUN_TEST(test_zba_decode);
    RUN_TEST(test_zba_execute);
    
    // Zbb
    RUN_TEST(test_zbb_decode);
    RUN_TEST(test_zbb_execute);
    
    // Zbs
    RUN_TEST(test_zbs_decode);
    RUN_TEST(test_zbs_execute);
    
    // Opcode generators
    RUN_TEST(test_opgen_all);
    
    std::cout << "\n========================================" << std::endl;
    std::cout << "Results: " << passed << " passed, " << failed << " failed" << std::endl;
    std::cout << "========================================" << std::endl;
    
    return failed ? 1 : 0;
}
