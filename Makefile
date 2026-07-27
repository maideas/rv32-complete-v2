# RISC-V Model Makefile

CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -O2

# Unified model headers (new architecture with Bus injection)
UNIFIED_HEADERS = riscv_common.hpp riscv_rv32i.hpp riscv_rv32m.hpp \
                  riscv_rv32c.hpp riscv_zicsr.hpp riscv_cpu.hpp

# Legacy model targets
LEGACY_TARGETS = rv32i_test rv32m_test rv32_zicsr_test rvc_test rvc_vector_gen

.PHONY: all unified legacy test test_unified test_legacy vectors clean

# Default: build and run unified model tests
all: unified

# ============================================================================
# New Unified Model (recommended)
# ============================================================================

unified: test_unified
	@echo "=== Running Unified Model Tests ==="
	./test_unified

test_unified: test_unified.cpp $(UNIFIED_HEADERS)
	$(CXX) $(CXXFLAGS) -o $@ $<

# ============================================================================
# Legacy Models (deprecated, kept for compatibility)
# ============================================================================

legacy: $(LEGACY_TARGETS)

test_legacy: $(LEGACY_TARGETS)
	@echo "=== Running Legacy RV32I Tests ==="
	./rv32i_test
	@echo "=== Running Legacy RV32M Tests ==="
	./rv32m_test
	@echo "=== Running Legacy Zicsr Tests ==="
	./rv32_zicsr_test
	@echo "=== Running Legacy RV32C Tests ==="
	./rvc_test

# RV32I Base Integer Instruction Set (legacy)
rv32i_test: rv32i_test.cpp rv32i_model.hpp
	$(CXX) $(CXXFLAGS) -o $@ rv32i_test.cpp

# RV32M Multiply-Divide Extension (legacy)
rv32m_test: rv32m_test.cpp rv32m_model.hpp
	$(CXX) $(CXXFLAGS) -o $@ rv32m_test.cpp

# Zicsr CSR Extension (legacy)
rv32_zicsr_test: rv32_zicsr_test.cpp rv32_zicsr_model.hpp
	$(CXX) $(CXXFLAGS) -o $@ rv32_zicsr_test.cpp

# RV32C Compressed Extension (legacy)
rvc_test: rvc_test.cpp rvc_model.hpp
	$(CXX) $(CXXFLAGS) -o $@ rvc_test.cpp

rvc_vector_gen: rvc_vector_gen.cpp rvc_model.hpp
	$(CXX) $(CXXFLAGS) -o $@ rvc_vector_gen.cpp

# ============================================================================
# Test Vector Generation (HDL verification)
# ============================================================================

vectors: rvc_vector_gen
	./rvc_vector_gen --csv rvc_test_vectors.csv
	./rvc_vector_gen --sv rvc_test_vectors.sv
	./rvc_vector_gen --verilog rvc_test_vectors.mem
	@echo "Generated: rvc_test_vectors.csv, rvc_test_vectors.sv, rvc_test_vectors.mem"

# ============================================================================
# All Tests
# ============================================================================

test: test_unified

# ============================================================================
# Clean
# ============================================================================

clean:
	rm -f test_unified debug_test debug_fib
	rm -f $(LEGACY_TARGETS)
	rm -f rvc_test_vectors.csv rvc_test_vectors.sv rvc_test_vectors.mem
