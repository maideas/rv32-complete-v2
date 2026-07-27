# RISC-V Unified Model

A clean, modular RISC-V RV32IMC + Zicsr instruction set model with a unified Bus interface for memory access.

## Architecture

The model is organized into several header-only components:

### Core Components

| File | Description |
|------|-------------|
| `riscv_common.hpp` | Common definitions: Bus interface, RegFile, SimpleMemory, utilities |
| `riscv_rv32i.hpp` | RV32I Base Integer instruction decoder and executor |
| `riscv_rv32m.hpp` | M Extension (Multiply-Divide) decoder and executor |
| `riscv_rv32c.hpp` | C Extension (Compressed 16-bit) decoder and executor |
| `riscv_zicsr.hpp` | Zicsr (CSR instructions) decoder, executor, and CSR file |
| `riscv_cpu.hpp` | Top-level CPU model integrating all extensions |

### Key Features

- **Injected Bus Interface**: All memory access goes through an abstract `Bus` class
- **Modular Design**: Each extension is independent and can be used standalone
- **No N Extension**: Deprecated user-level interrupt CSRs have been removed
- **Clean Namespace**: All code is in the `riscv` namespace with sub-namespaces

## Bus Interface

The `Bus` class provides a unified interface for memory access:

```cpp
class Bus {
public:
    virtual uint8_t read8(uint32_t addr) = 0;
    virtual void write8(uint32_t addr, uint8_t data) = 0;
    virtual uint16_t read16(uint32_t addr) = 0;
    virtual void write16(uint32_t addr, uint16_t data) = 0;
    virtual uint32_t read32(uint32_t addr) = 0;
    virtual void write32(uint32_t addr, uint32_t data) = 0;
    virtual uint32_t fetch32(uint32_t addr);  // For instruction fetch
    virtual uint16_t fetch16(uint32_t addr);  // For compressed fetch
};
```

A `SimpleMemory` implementation is provided for testing.

## Usage

### Basic Usage

```cpp
#include "riscv_cpu.hpp"

using namespace riscv;

int main() {
    // Create a system with default configuration
    System sys;
    
    // Load a program
    uint32_t program[] = {
        0x00500093,  // addi x1, x0, 5
        0x00300113,  // addi x2, x0, 3
        0x002081B3,  // add x3, x1, x2
        0x00000073,  // ecall
    };
    sys.load_program(0, program, 4);
    
    // Run until trap
    sys.run();
    
    // Check result
    printf("x3 = %d\n", sys.cpu.regs.read(3));  // Should print 8
    
    return 0;
}
```

### Custom Bus Implementation

```cpp
#include "riscv_cpu.hpp"

class MyBus : public riscv::Bus {
    // Implement memory-mapped I/O, caching, etc.
    uint8_t read8(uint32_t addr) override { /* ... */ }
    // ...
};

int main() {
    MyBus bus;
    riscv::CPU cpu;
    
    // Step execution with custom bus
    auto result = cpu.step(bus);
}
```

### Configuration

```cpp
riscv::CPUConfig config;
config.enable_m_extension = true;   // Enable multiply-divide
config.enable_c_extension = true;   // Enable compressed instructions
config.enable_zicsr = true;         // Enable CSR instructions
config.reset_vector = 0x80000000;   // Start address
config.mtvec_reset = 0x80000100;    // Trap vector

riscv::CPU cpu(config);
```

## Building Tests

```bash
g++ -std=c++17 -O2 -o test_unified test_unified.cpp
./test_unified
```

## Model Hierarchy

```
riscv::System
├── riscv::CPU
│   ├── riscv::RegFile (x0-x31)
│   ├── riscv::zicsr::CSRFile
│   ├── riscv::rv32i::Decoder / Executor
│   ├── riscv::rv32m::Decoder / Executor
│   ├── riscv::rv32c::Decoder / Executor
│   └── riscv::zicsr::Decoder / Executor
└── riscv::SimpleMemory (implements Bus)
```

## Changes from Previous Version

1. **Removed N Extension**: All user-level interrupt CSRs (`ustatus`, `uie`, `utvec`, etc.) have been removed as the N extension was deprecated and removed from the ratified RISC-V specification.

2. **Unified Bus Interface**: Memory access is now through an injected `Bus` object instead of separate Memory interfaces in each module.

3. **Single Namespace**: All components use the `riscv` namespace with logical sub-namespaces.

4. **Top-Level CPU Class**: A new `riscv::CPU` class coordinates all decoder/executor modules.

## Supported Instructions

### RV32I (40 instructions)
- R-type: ADD, SUB, SLL, SLT, SLTU, XOR, SRL, SRA, OR, AND
- I-type: ADDI, SLTI, SLTIU, XORI, ORI, ANDI, SLLI, SRLI, SRAI
- Load: LB, LH, LW, LBU, LHU
- Store: SB, SH, SW
- Branch: BEQ, BNE, BLT, BGE, BLTU, BGEU
- Jump: JAL, JALR
- Upper: LUI, AUIPC
- System: ECALL, EBREAK, FENCE, FENCE.I

### M Extension (8 instructions)
- MUL, MULH, MULHSU, MULHU
- DIV, DIVU, REM, REMU

### C Extension (compressed, 28 instructions)
- C.LW, C.SW, C.LWSP, C.SWSP
- C.ADDI, C.ADDI4SPN, C.ADDI16SP, C.LI, C.LUI
- C.SRLI, C.SRAI, C.ANDI, C.SLLI
- C.SUB, C.XOR, C.OR, C.AND, C.MV, C.ADD
- C.J, C.JAL, C.JR, C.JALR
- C.BEQZ, C.BNEZ
- C.NOP, C.EBREAK

### Zicsr (6 instructions)
- CSRRW, CSRRS, CSRRC
- CSRRWI, CSRRSI, CSRRCI

## CSRs Supported

### Machine-Level
- mstatus, misa, medeleg, mideleg, mie, mtvec, mcounteren
- mscratch, mepc, mcause, mtval, mip
- mcycle, minstret, mcycleh, minstreth
- mvendorid, marchid, mimpid, mhartid

### Supervisor-Level  
- sstatus, sie, stvec, scounteren
- sscratch, sepc, scause, stval, sip, satp

### User-Level
- cycle, time, instret (read-only shadows)
- cycleh, timeh, instreth
- fflags, frm, fcsr (floating-point status)
