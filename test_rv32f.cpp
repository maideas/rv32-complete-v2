/*******************************************************************************
 * RISC-V RV32F and RV32FC Floating-Point Extension Test Suite
 ******************************************************************************/

#include "riscv_rv32f.hpp"
#include "riscv_rv32fc.hpp"
#include "riscv_rv32f_opgen.hpp"
#include "riscv_rv32fc_opgen.hpp"
#include "riscv_common.hpp"
#include <iostream>
#include <iomanip>
#include <cassert>
#include <cmath>
#include <set>

using namespace riscv;

namespace f_opgen = riscv::rv32f::opgen;
namespace fc_opgen = riscv::rv32fc::opgen;

#define TEST(name) std::cout << "\n=== " << name << " ===" << std::endl
#define CHECK(cond, msg) do { \
    if (!(cond)) { \
        std::cerr << "FAIL: " << msg << std::endl; \
        return false; \
    } \
} while(0)
#define PASS(msg) std::cout << "PASS: " << msg << std::endl; return true

// ============================================================================
// Helper Functions
// ============================================================================

float bits_to_float(uint32_t bits) {
    float f;
    std::memcpy(&f, &bits, sizeof(f));
    return f;
}

uint32_t float_to_bits(float f) {
    uint32_t bits;
    std::memcpy(&bits, &f, sizeof(bits));
    return bits;
}

// ============================================================================
// RV32F Decoder Tests
// ============================================================================

bool test_f_decode_all_types() {
    TEST("F: Decode All Instruction Types");
    
    rv32f::Decoder decoder;
    
    struct TestCase {
        uint32_t encoding;
        rv32f::InstrType expected;
        const char* name;
    };
    
    TestCase cases[] = {
        { rv32f::encode::flw(1, 2, 100), rv32f::InstrType::FLW, "FLW" },
        { rv32f::encode::fsw(1, 2, 100), rv32f::InstrType::FSW, "FSW" },
        { rv32f::encode::fadd_s(1, 2, 3), rv32f::InstrType::FADD_S, "FADD.S" },
        { rv32f::encode::fsub_s(1, 2, 3), rv32f::InstrType::FSUB_S, "FSUB.S" },
        { rv32f::encode::fmul_s(1, 2, 3), rv32f::InstrType::FMUL_S, "FMUL.S" },
        { rv32f::encode::fdiv_s(1, 2, 3), rv32f::InstrType::FDIV_S, "FDIV.S" },
        { rv32f::encode::fsqrt_s(1, 2), rv32f::InstrType::FSQRT_S, "FSQRT.S" },
        { rv32f::encode::fmin_s(1, 2, 3), rv32f::InstrType::FMIN_S, "FMIN.S" },
        { rv32f::encode::fmax_s(1, 2, 3), rv32f::InstrType::FMAX_S, "FMAX.S" },
        { rv32f::encode::fmadd_s(1, 2, 3, 4), rv32f::InstrType::FMADD_S, "FMADD.S" },
        { rv32f::encode::fmsub_s(1, 2, 3, 4), rv32f::InstrType::FMSUB_S, "FMSUB.S" },
        { rv32f::encode::fnmadd_s(1, 2, 3, 4), rv32f::InstrType::FNMADD_S, "FNMADD.S" },
        { rv32f::encode::fnmsub_s(1, 2, 3, 4), rv32f::InstrType::FNMSUB_S, "FNMSUB.S" },
        { rv32f::encode::fcvt_w_s(1, 2), rv32f::InstrType::FCVT_W_S, "FCVT.W.S" },
        { rv32f::encode::fcvt_wu_s(1, 2), rv32f::InstrType::FCVT_WU_S, "FCVT.WU.S" },
        { rv32f::encode::fcvt_s_w(1, 2), rv32f::InstrType::FCVT_S_W, "FCVT.S.W" },
        { rv32f::encode::fcvt_s_wu(1, 2), rv32f::InstrType::FCVT_S_WU, "FCVT.S.WU" },
        { rv32f::encode::fmv_x_w(1, 2), rv32f::InstrType::FMV_X_W, "FMV.X.W" },
        { rv32f::encode::fmv_w_x(1, 2), rv32f::InstrType::FMV_W_X, "FMV.W.X" },
        { rv32f::encode::feq_s(1, 2, 3), rv32f::InstrType::FEQ_S, "FEQ.S" },
        { rv32f::encode::flt_s(1, 2, 3), rv32f::InstrType::FLT_S, "FLT.S" },
        { rv32f::encode::fle_s(1, 2, 3), rv32f::InstrType::FLE_S, "FLE.S" },
        { rv32f::encode::fsgnj_s(1, 2, 3), rv32f::InstrType::FSGNJ_S, "FSGNJ.S" },
        { rv32f::encode::fsgnjn_s(1, 2, 3), rv32f::InstrType::FSGNJN_S, "FSGNJN.S" },
        { rv32f::encode::fsgnjx_s(1, 2, 3), rv32f::InstrType::FSGNJX_S, "FSGNJX.S" },
        { rv32f::encode::fclass_s(1, 2), rv32f::InstrType::FCLASS_S, "FCLASS.S" },
    };
    
    for (const auto& tc : cases) {
        auto decoded = decoder.decode(tc.encoding);
        std::cout << "  " << std::setw(12) << tc.name << ": " << decoded.mnemonic() << std::endl;
        CHECK(decoded.type == tc.expected, tc.name);
    }
    
    PASS("All F instruction types decoded correctly");
}

// ============================================================================
// RV32F Executor Tests
// ============================================================================

bool test_f_load_store() {
    TEST("F: Load/Store (FLW/FSW)");
    
    SimpleMemory mem(1024);
    RegFile iregs;
    rv32f::FRegFile fregs;
    rv32f::Decoder decoder;
    rv32f::Executor executor;
    rv32f::FCSR fcsr;
    
    float test_val = 3.14159f;
    uint32_t bits = float_to_bits(test_val);
    mem.write32(0x100, bits);
    iregs.write(10, 0x100);
    
    // FLW f1, 0(x10)
    auto flw_instr = decoder.decode(rv32f::encode::flw(1, 10, 0));
    auto result = executor.execute(flw_instr, iregs, fregs, mem, fcsr);
    
    CHECK(result.valid, "FLW executed");
    CHECK(std::abs(fregs.read(1) - test_val) < 1e-6f, "FLW loaded value");
    
    // FSW f1, 16(x10) -> store to 0x110
    auto fsw_instr = decoder.decode(rv32f::encode::fsw(1, 10, 16));
    result = executor.execute(fsw_instr, iregs, fregs, mem, fcsr);
    
    CHECK(result.valid, "FSW executed");
    CHECK(mem.read32(0x110) == bits, "FSW stored value");
    
    PASS("FLW/FSW");
}

bool test_f_arithmetic() {
    TEST("F: Arithmetic Operations");
    
    SimpleMemory mem(1024);
    RegFile iregs;
    rv32f::FRegFile fregs;
    rv32f::Decoder decoder;
    rv32f::Executor executor;
    rv32f::FCSR fcsr;
    
    fregs.write(1, 10.0f);
    fregs.write(2, 3.0f);
    
    // FADD.S f3, f1, f2
    auto add_instr = decoder.decode(rv32f::encode::fadd_s(3, 1, 2));
    executor.execute(add_instr, iregs, fregs, mem, fcsr);
    CHECK(std::abs(fregs.read(3) - 13.0f) < 1e-6f, "FADD.S: 10 + 3 = 13");
    
    // FSUB.S f4, f1, f2
    auto sub_instr = decoder.decode(rv32f::encode::fsub_s(4, 1, 2));
    executor.execute(sub_instr, iregs, fregs, mem, fcsr);
    CHECK(std::abs(fregs.read(4) - 7.0f) < 1e-6f, "FSUB.S: 10 - 3 = 7");
    
    // FMUL.S f5, f1, f2
    auto mul_instr = decoder.decode(rv32f::encode::fmul_s(5, 1, 2));
    executor.execute(mul_instr, iregs, fregs, mem, fcsr);
    CHECK(std::abs(fregs.read(5) - 30.0f) < 1e-6f, "FMUL.S: 10 * 3 = 30");
    
    // FDIV.S f6, f1, f2
    auto div_instr = decoder.decode(rv32f::encode::fdiv_s(6, 1, 2));
    executor.execute(div_instr, iregs, fregs, mem, fcsr);
    CHECK(std::abs(fregs.read(6) - 10.0f/3.0f) < 1e-6f, "FDIV.S: 10 / 3");
    
    // FSQRT.S f7, f1
    fregs.write(1, 16.0f);
    auto sqrt_instr = decoder.decode(rv32f::encode::fsqrt_s(7, 1));
    executor.execute(sqrt_instr, iregs, fregs, mem, fcsr);
    CHECK(std::abs(fregs.read(7) - 4.0f) < 1e-6f, "FSQRT.S: sqrt(16) = 4");
    
    PASS("Arithmetic operations");
}

bool test_f_fma() {
    TEST("F: Fused Multiply-Add");
    
    SimpleMemory mem(1024);
    RegFile iregs;
    rv32f::FRegFile fregs;
    rv32f::Decoder decoder;
    rv32f::Executor executor;
    rv32f::FCSR fcsr;
    
    fregs.write(1, 2.0f);  // a
    fregs.write(2, 3.0f);  // b
    fregs.write(3, 4.0f);  // c
    
    // FMADD.S f4, f1, f2, f3  -> a*b + c = 2*3 + 4 = 10
    auto fmadd_instr = decoder.decode(rv32f::encode::fmadd_s(4, 1, 2, 3));
    executor.execute(fmadd_instr, iregs, fregs, mem, fcsr);
    CHECK(std::abs(fregs.read(4) - 10.0f) < 1e-6f, "FMADD.S: 2*3 + 4 = 10");
    
    // FMSUB.S f5, f1, f2, f3  -> a*b - c = 2*3 - 4 = 2
    auto fmsub_instr = decoder.decode(rv32f::encode::fmsub_s(5, 1, 2, 3));
    executor.execute(fmsub_instr, iregs, fregs, mem, fcsr);
    CHECK(std::abs(fregs.read(5) - 2.0f) < 1e-6f, "FMSUB.S: 2*3 - 4 = 2");
    
    // FNMADD.S f6, f1, f2, f3  -> -(a*b + c) = -(2*3 + 4) = -10
    auto fnmadd_instr = decoder.decode(rv32f::encode::fnmadd_s(6, 1, 2, 3));
    executor.execute(fnmadd_instr, iregs, fregs, mem, fcsr);
    CHECK(std::abs(fregs.read(6) - (-10.0f)) < 1e-6f, "FNMADD.S: -(2*3 + 4) = -10");
    
    // FNMSUB.S f7, f1, f2, f3  -> -(a*b - c) = -(2*3 - 4) = -2
    auto fnmsub_instr = decoder.decode(rv32f::encode::fnmsub_s(7, 1, 2, 3));
    executor.execute(fnmsub_instr, iregs, fregs, mem, fcsr);
    CHECK(std::abs(fregs.read(7) - (-2.0f)) < 1e-6f, "FNMSUB.S: -(2*3 - 4) = -2");
    
    PASS("Fused multiply-add");
}

bool test_f_conversion() {
    TEST("F: Conversion Operations");
    
    SimpleMemory mem(1024);
    RegFile iregs;
    rv32f::FRegFile fregs;
    rv32f::Decoder decoder;
    rv32f::Executor executor;
    rv32f::FCSR fcsr;
    
    // FCVT.S.W: int to float
    iregs.write(1, 42);
    auto cvt_s_w = decoder.decode(rv32f::encode::fcvt_s_w(2, 1));
    executor.execute(cvt_s_w, iregs, fregs, mem, fcsr);
    CHECK(std::abs(fregs.read(2) - 42.0f) < 1e-6f, "FCVT.S.W: 42 -> 42.0");
    
    // FCVT.S.WU: unsigned int to float
    iregs.write(1, 0xFFFFFFFF);
    auto cvt_s_wu = decoder.decode(rv32f::encode::fcvt_s_wu(3, 1));
    executor.execute(cvt_s_wu, iregs, fregs, mem, fcsr);
    CHECK(fregs.read(3) > 4e9f, "FCVT.S.WU: 0xFFFFFFFF -> ~4.29e9");
    
    // FCVT.W.S: float to int
    fregs.write(4, 123.7f);
    auto cvt_w_s = decoder.decode(rv32f::encode::fcvt_w_s(5, 4));
    executor.execute(cvt_w_s, iregs, fregs, mem, fcsr);
    CHECK(iregs.read(5) == 124 || iregs.read(5) == 123, "FCVT.W.S: 123.7 -> 123 or 124");
    
    // FCVT.W.S with negative
    fregs.write(6, -10.5f);
    auto cvt_w_s_neg = decoder.decode(rv32f::encode::fcvt_w_s(7, 6));
    executor.execute(cvt_w_s_neg, iregs, fregs, mem, fcsr);
    int32_t result = static_cast<int32_t>(iregs.read(7));
    CHECK(result == -10 || result == -11, "FCVT.W.S: -10.5 -> -10 or -11");
    
    PASS("Conversion operations");
}

bool test_f_compare() {
    TEST("F: Compare Operations");
    
    SimpleMemory mem(1024);
    RegFile iregs;
    rv32f::FRegFile fregs;
    rv32f::Decoder decoder;
    rv32f::Executor executor;
    rv32f::FCSR fcsr;
    
    fregs.write(1, 5.0f);
    fregs.write(2, 10.0f);
    fregs.write(3, 5.0f);
    
    // FEQ.S x4, f1, f3  (5.0 == 5.0)
    auto feq = decoder.decode(rv32f::encode::feq_s(4, 1, 3));
    executor.execute(feq, iregs, fregs, mem, fcsr);
    CHECK(iregs.read(4) == 1, "FEQ.S: 5.0 == 5.0");
    
    // FEQ.S x5, f1, f2  (5.0 == 10.0)
    auto feq2 = decoder.decode(rv32f::encode::feq_s(5, 1, 2));
    executor.execute(feq2, iregs, fregs, mem, fcsr);
    CHECK(iregs.read(5) == 0, "FEQ.S: 5.0 != 10.0");
    
    // FLT.S x6, f1, f2  (5.0 < 10.0)
    auto flt = decoder.decode(rv32f::encode::flt_s(6, 1, 2));
    executor.execute(flt, iregs, fregs, mem, fcsr);
    CHECK(iregs.read(6) == 1, "FLT.S: 5.0 < 10.0");
    
    // FLE.S x7, f1, f3  (5.0 <= 5.0)
    auto fle = decoder.decode(rv32f::encode::fle_s(7, 1, 3));
    executor.execute(fle, iregs, fregs, mem, fcsr);
    CHECK(iregs.read(7) == 1, "FLE.S: 5.0 <= 5.0");
    
    PASS("Compare operations");
}

bool test_f_sign_inject() {
    TEST("F: Sign Injection");
    
    SimpleMemory mem(1024);
    RegFile iregs;
    rv32f::FRegFile fregs;
    rv32f::Decoder decoder;
    rv32f::Executor executor;
    rv32f::FCSR fcsr;
    
    fregs.write(1, 5.0f);
    fregs.write(2, -3.0f);
    
    // FSGNJ.S: copy sign from f2 to f1
    auto fsgnj = decoder.decode(rv32f::encode::fsgnj_s(3, 1, 2));
    executor.execute(fsgnj, iregs, fregs, mem, fcsr);
    CHECK(fregs.read(3) == -5.0f, "FSGNJ.S: 5.0 with sign of -3.0 = -5.0");
    
    // FSGNJN.S: copy negated sign
    auto fsgnjn = decoder.decode(rv32f::encode::fsgnjn_s(4, 1, 2));
    executor.execute(fsgnjn, iregs, fregs, mem, fcsr);
    CHECK(fregs.read(4) == 5.0f, "FSGNJN.S: 5.0 with negated sign of -3.0 = 5.0");
    
    // FSGNJX.S: XOR signs
    auto fsgnjx = decoder.decode(rv32f::encode::fsgnjx_s(5, 1, 2));
    executor.execute(fsgnjx, iregs, fregs, mem, fcsr);
    CHECK(fregs.read(5) == -5.0f, "FSGNJX.S: 5.0 XOR sign with -3.0 = -5.0");
    
    // Pseudo: FMV.S (FSGNJ with same source)
    auto fmv = decoder.decode(rv32f::encode::fmv_s(6, 1));
    executor.execute(fmv, iregs, fregs, mem, fcsr);
    CHECK(fregs.read(6) == 5.0f, "FMV.S: copy 5.0");
    
    // Pseudo: FNEG.S
    auto fneg = decoder.decode(rv32f::encode::fneg_s(7, 1));
    executor.execute(fneg, iregs, fregs, mem, fcsr);
    CHECK(fregs.read(7) == -5.0f, "FNEG.S: negate 5.0");
    
    // Pseudo: FABS.S
    fregs.write(8, -7.0f);
    auto fabs = decoder.decode(rv32f::encode::fabs_s(9, 8));
    executor.execute(fabs, iregs, fregs, mem, fcsr);
    CHECK(fregs.read(9) == 7.0f, "FABS.S: abs(-7.0) = 7.0");
    
    PASS("Sign injection");
}

bool test_f_classify() {
    TEST("F: Classification");
    
    SimpleMemory mem(1024);
    RegFile iregs;
    rv32f::FRegFile fregs;
    rv32f::Decoder decoder;
    rv32f::Executor executor;
    rv32f::FCSR fcsr;
    
    // Positive normal
    fregs.write(1, 5.0f);
    auto fclass1 = decoder.decode(rv32f::encode::fclass_s(10, 1));
    executor.execute(fclass1, iregs, fregs, mem, fcsr);
    CHECK(iregs.read(10) == static_cast<uint32_t>(rv32f::FClass::POS_NORMAL), "FCLASS: +normal");
    
    // Negative normal
    fregs.write(2, -5.0f);
    auto fclass2 = decoder.decode(rv32f::encode::fclass_s(11, 2));
    executor.execute(fclass2, iregs, fregs, mem, fcsr);
    CHECK(iregs.read(11) == static_cast<uint32_t>(rv32f::FClass::NEG_NORMAL), "FCLASS: -normal");
    
    // Positive zero
    fregs.write(3, 0.0f);
    auto fclass3 = decoder.decode(rv32f::encode::fclass_s(12, 3));
    executor.execute(fclass3, iregs, fregs, mem, fcsr);
    CHECK(iregs.read(12) == static_cast<uint32_t>(rv32f::FClass::POS_ZERO), "FCLASS: +zero");
    
    // Positive infinity
    fregs.write_bits(4, 0x7F800000);
    auto fclass4 = decoder.decode(rv32f::encode::fclass_s(13, 4));
    executor.execute(fclass4, iregs, fregs, mem, fcsr);
    CHECK(iregs.read(13) == static_cast<uint32_t>(rv32f::FClass::POS_INF), "FCLASS: +inf");
    
    PASS("Classification");
}

// ============================================================================
// RV32FC Decoder Tests
// ============================================================================

bool test_fc_decode() {
    TEST("FC: Decode Compressed Float Instructions");
    
    rv32fc::Decoder decoder;
    
    // C.FLW f8, 4(x8)
    auto c_flw = decoder.decode(rv32fc::encode::c_flw(8, 8, 4));
    CHECK(c_flw.type == rv32fc::InstrType::C_FLW, "C.FLW type");
    CHECK(c_flw.rd == 8, "C.FLW rd");
    CHECK(c_flw.rs1 == 8, "C.FLW rs1");
    CHECK(c_flw.uimm == 4, "C.FLW uimm");
    std::cout << "  " << c_flw.mnemonic() << std::endl;
    
    // C.FSW f9, 8(x10)
    auto c_fsw = decoder.decode(rv32fc::encode::c_fsw(9, 10, 8));
    CHECK(c_fsw.type == rv32fc::InstrType::C_FSW, "C.FSW type");
    std::cout << "  " << c_fsw.mnemonic() << std::endl;
    
    // C.FLWSP f5, 64(sp)
    auto c_flwsp = decoder.decode(rv32fc::encode::c_flwsp(5, 64));
    CHECK(c_flwsp.type == rv32fc::InstrType::C_FLWSP, "C.FLWSP type");
    CHECK(c_flwsp.rd == 5, "C.FLWSP rd");
    CHECK(c_flwsp.uimm == 64, "C.FLWSP uimm");
    std::cout << "  " << c_flwsp.mnemonic() << std::endl;
    
    // C.FSWSP f10, 128(sp)
    auto c_fswsp = decoder.decode(rv32fc::encode::c_fswsp(10, 128));
    CHECK(c_fswsp.type == rv32fc::InstrType::C_FSWSP, "C.FSWSP type");
    CHECK(c_fswsp.uimm == 128, "C.FSWSP uimm");
    std::cout << "  " << c_fswsp.mnemonic() << std::endl;
    
    PASS("Compressed float decode");
}

bool test_fc_execute() {
    TEST("FC: Execute Compressed Float Instructions");
    
    SimpleMemory mem(1024);
    RegFile iregs;
    rv32f::FRegFile fregs;
    rv32fc::Decoder decoder;
    rv32fc::Executor executor;
    
    // Setup
    float test_val = 2.71828f;
    mem.write32(0x200, float_to_bits(test_val));
    iregs.write(8, 0x200);   // x8 as base
    iregs.write(2, 0x300);   // sp
    
    // C.FLW f8, 0(x8)
    auto c_flw = decoder.decode(rv32fc::encode::c_flw(8, 8, 0));
    auto result = executor.execute(c_flw, iregs, fregs, mem);
    CHECK(result.valid, "C.FLW executed");
    CHECK(std::abs(fregs.read(8) - test_val) < 1e-6f, "C.FLW loaded value");
    
    // C.FSW f8, 4(x8) -> store to 0x204
    auto c_fsw = decoder.decode(rv32fc::encode::c_fsw(8, 8, 4));
    result = executor.execute(c_fsw, iregs, fregs, mem);
    CHECK(result.valid, "C.FSW executed");
    CHECK(mem.read32(0x204) == float_to_bits(test_val), "C.FSW stored value");
    
    // Store to sp-relative location and load back
    fregs.write(10, 1.414f);
    auto c_fswsp = decoder.decode(rv32fc::encode::c_fswsp(10, 8));
    result = executor.execute(c_fswsp, iregs, fregs, mem);
    CHECK(result.valid, "C.FSWSP executed");
    CHECK(mem.read32(0x308) == float_to_bits(1.414f), "C.FSWSP stored to sp+8");
    
    auto c_flwsp = decoder.decode(rv32fc::encode::c_flwsp(11, 8));
    result = executor.execute(c_flwsp, iregs, fregs, mem);
    CHECK(result.valid, "C.FLWSP executed");
    CHECK(std::abs(fregs.read(11) - 1.414f) < 1e-6f, "C.FLWSP loaded from sp+8");
    
    PASS("Compressed float execute");
}

// ============================================================================
// Opcode Generator Tests
// ============================================================================

bool test_f_opgen() {
    TEST("F: Opcode Generator");
    
    f_opgen::OpcodeGenerator gen(12345);
    rv32f::Decoder decoder;
    
    std::cout << "  Generate each type:" << std::endl;
    for (int i = 0; i < static_cast<int>(f_opgen::InstrType::COUNT); i++) {
        auto type = static_cast<f_opgen::InstrType>(i);
        uint32_t opcode = gen.generate(type);
        auto decoded = decoder.decode(opcode);
        
        std::cout << "    " << std::setw(12) << f_opgen::OpcodeGenerator::instr_name(type)
                  << ": 0x" << std::hex << std::setfill('0') << std::setw(8) << opcode
                  << std::dec << std::setfill(' ')
                  << " -> " << decoded.mnemonic() << std::endl;
        
        CHECK(decoded.type != rv32f::InstrType::ILLEGAL, f_opgen::OpcodeGenerator::instr_name(type));
    }
    
    // Random generation test
    int valid = 0, invalid = 0;
    std::set<std::string> seen;
    
    for (int i = 0; i < 2000; i++) {
        uint32_t opcode = gen.generate_random();
        auto decoded = decoder.decode(opcode);
        
        if (decoded.type != rv32f::InstrType::ILLEGAL) {
            valid++;
            std::string mnem = decoded.mnemonic();
            size_t space = mnem.find(' ');
            if (space != std::string::npos) {
                // Strip rounding mode suffix
                std::string base = mnem.substr(0, space);
                size_t comma = base.find(',');
                if (comma != std::string::npos) base = base.substr(0, comma);
                seen.insert(base);
            }
        } else {
            invalid++;
        }
    }
    
    std::cout << "  Random: " << valid << " valid, " << invalid << " invalid" << std::endl;
    std::cout << "  Types seen (" << seen.size() << "): ";
    for (const auto& t : seen) std::cout << t << " ";
    std::cout << std::endl;
    
    CHECK(invalid == 0, "All random opcodes valid");
    
    PASS("F opcode generator");
}

bool test_fc_opgen() {
    TEST("FC: Compressed Opcode Generator");
    
    fc_opgen::OpcodeGenerator gen(12345);
    rv32fc::Decoder decoder;
    
    std::cout << "  Generate each type:" << std::endl;
    for (int i = 0; i < static_cast<int>(fc_opgen::InstrType::COUNT); i++) {
        auto type = static_cast<fc_opgen::InstrType>(i);
        uint16_t opcode = gen.generate(type);
        auto decoded = decoder.decode(opcode);
        
        std::cout << "    " << std::setw(10) << fc_opgen::OpcodeGenerator::instr_name(type)
                  << ": 0x" << std::hex << std::setfill('0') << std::setw(4) << opcode
                  << std::dec << std::setfill(' ')
                  << " -> " << decoded.mnemonic() << std::endl;
        
        CHECK(decoded.type != rv32fc::InstrType::ILLEGAL, fc_opgen::OpcodeGenerator::instr_name(type));
    }
    
    // Random generation test
    int valid = 0, invalid = 0;
    
    for (int i = 0; i < 500; i++) {
        uint16_t opcode = gen.generate_random();
        auto decoded = decoder.decode(opcode);
        
        if (decoded.type != rv32fc::InstrType::ILLEGAL) valid++;
        else invalid++;
    }
    
    std::cout << "  Random: " << valid << " valid, " << invalid << " invalid" << std::endl;
    
    CHECK(invalid == 0, "All random FC opcodes valid");
    
    // Test offset ranges
    std::cout << "  Checking offset ranges:" << std::endl;
    uint32_t min_off = UINT32_MAX, max_off = 0;
    
    for (int i = 0; i < 500; i++) {
        auto decoded = decoder.decode(gen.generate(fc_opgen::InstrType::C_FLW));
        if (decoded.uimm < min_off) min_off = decoded.uimm;
        if (decoded.uimm > max_off) max_off = decoded.uimm;
    }
    std::cout << "    C.FLW offset: " << min_off << " - " << max_off << " (expected 0-124)" << std::endl;
    CHECK(min_off == 0 || max_off <= 124, "C.FLW offset range");
    
    min_off = UINT32_MAX; max_off = 0;
    for (int i = 0; i < 500; i++) {
        auto decoded = decoder.decode(gen.generate(fc_opgen::InstrType::C_FLWSP));
        if (decoded.uimm < min_off) min_off = decoded.uimm;
        if (decoded.uimm > max_off) max_off = decoded.uimm;
    }
    std::cout << "    C.FLWSP offset: " << min_off << " - " << max_off << " (expected 0-252)" << std::endl;
    
    PASS("FC opcode generator");
}

// ============================================================================
// Main
// ============================================================================

int main() {
    std::cout << "========================================" << std::endl;
    std::cout << "RV32F/FC Floating-Point Test Suite" << std::endl;
    std::cout << "========================================" << std::endl;
    
    int passed = 0, failed = 0;
    
    #define RUN_TEST(fn) do { if (fn()) passed++; else failed++; } while(0)
    
    // RV32F tests
    RUN_TEST(test_f_decode_all_types);
    RUN_TEST(test_f_load_store);
    RUN_TEST(test_f_arithmetic);
    RUN_TEST(test_f_fma);
    RUN_TEST(test_f_conversion);
    RUN_TEST(test_f_compare);
    RUN_TEST(test_f_sign_inject);
    RUN_TEST(test_f_classify);
    
    // RV32FC tests
    RUN_TEST(test_fc_decode);
    RUN_TEST(test_fc_execute);
    
    // Opcode generator tests
    RUN_TEST(test_f_opgen);
    RUN_TEST(test_fc_opgen);
    
    std::cout << "\n========================================" << std::endl;
    std::cout << "Results: " << passed << " passed, " << failed << " failed" << std::endl;
    std::cout << "========================================" << std::endl;
    
    return failed ? 1 : 0;
}
