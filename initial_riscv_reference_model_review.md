# Review: RV32IMAC_Zicsr_Zifencei_Zba_Zbb_Zbs_Zicond C++ Reference Model

**Scope:** 25 header files (opcode generators, decoders, encoders, executors, CPU/system model).
**Method:** Full source review against the ratified RISC-V Unprivileged/Privileged specs, plus compilation (g++ -Wall -Wextra -Wpedantic, UBSan) and targeted behavioral tests (decoder golden checks, opgen→decoder round trips of 20,000 instructions per extension, composed-CPU probes). All numbered findings below were empirically confirmed unless marked "by inspection".

**Verdict:** Not production-ready as a verification reference model. The per-extension decoders/executors are largely correct in isolation, but the model has one wrong instruction encoding (czero.nez), several execution bugs, systematically missing illegal-instruction detection, an incomplete privileged layer, and — most importantly — the top-level CPU does not implement the advertised configuration.

---

## 1. Configuration / integration completeness — CRITICAL

**1.1 The composed CPU implements only RV32IMC_Zicsr.**
`riscv_cpu.hpp` includes and dispatches only `rv32i`, `rv32m`, `rv32c`, `zicsr`. The A, Zba, Zbb, Zbs, Zicond models and the standalone Zifencei module exist as files but are never wired into `CPU::step()` or `CPU::disasm()`, and `CPUConfig` has no enable flags for them. Confirmed: executing `amoadd.w` and `lr.w` through `CPU::step()` traps as illegal instruction. Every atomic and bit-manipulation stimulus will therefore mismatch the DUT.

**1.2 MISA does not advertise A** (reads 0x40001104 — I, M, C only). Once A is integrated, bit 0 must be set. (Zba/Zbb/Zbs/Zicond/Zifencei correctly do not appear in `misa`.)

**1.3 MRET is not implemented at all.** The model takes traps (writes `mepc`, `mcause`, updates `mstatus`), but there is no way to return from one. Any directed or random test that enters a trap handler cannot complete. WFI is also absent (acceptable if the DUT treats it as illegal or NOP, but see 2.1 — it currently decodes as EBREAK).

**1.4 Out-of-scope F/FC files.** `riscv_rv32f*.hpp` and `riscv_rv32fc*.hpp` implement the F extension and C.FLW/C.FSW/C.FLWSP/C.FSWSP, which are not part of the target configuration and are not integrated. They should be removed from the delivery, or clearly separated, to avoid accidental use. Related: the CSR file implements `fflags`/`frm`/`fcsr` as live registers — on an F-less DUT these accesses must raise illegal instruction; the model silently succeeds.

**1.5 No Zicsr opcode generator.** Every extension in the configuration has an opgen except Zicsr — CSR instruction stimulus cannot be generated. (Zifencei's opgen exists; note that FENCE.I is also redundantly decoded inside the RV32I module, and it is that duplicate path the CPU actually uses.)

---

## 2. Encoding / decode correctness

**2.1 CRITICAL — SYSTEM decode collapses everything to EBREAK.**
`rv32i::Decoder::decode_system()`:
```cpp
if (d.funct3 == 0) d.type = (d.raw == 0x00000073) ? ECALL : EBREAK;
```
Any SYSTEM instruction with funct3=0 that is not exactly ECALL decodes as EBREAK — confirmed for MRET (0x30200073) and WFI (0x10500073), and it equally applies to arbitrary garbage in that space. EBREAK must be matched exactly against 0x00100073, MRET decoded and executed, and everything else raised as illegal.

**2.2 CRITICAL — czero.nez uses a wrong, colliding encoding.**
The model (decoder, executor dispatch, encoder, and opgen consistently) encodes CZERO.NEZ as funct7=0b0000101, funct3=0b101. The ratified Zicond spec defines <cite index="5-1,6-1">czero.nez as funct3 = 0x7 with funct7 = 0x7 (0b0000111), i.e. the same funct7 as czero.eqz</cite>. Confirmed consequences:
- A spec-encoded czero.nez (0x0E...7033 pattern) is rejected as illegal by the Zicond decoder.
- The model's "czero.nez" bit pattern is exactly Zbb **MINU** — the Zbb decoder disassembles the generated opcode as `minu`. Generated stimulus would execute MINU on the DUT while the reference computes conditional-zero semantics, and the two decoders claim the same encoding, making integrated dispatch ambiguous.

**2.3 CRITICAL for verification — non-canonical encodings execute instead of trapping (RV32I).**
The I decoder ignores funct7 except where it selects SUB/SRA/SRAI:
- OP with any reserved funct7 (e.g. 0x7F) executes as ADD/SLL/etc. — confirmed.
- With `enable_m_extension = false`, a MUL encoding executes as ADD (funct7=0000001 unchecked) — confirmed.
- SLLI with imm[5]=1 (shamt ≥ 32, reserved on RV32) executes as `slli shamt&31` — confirmed. SRLI accepts any funct7 other than SRA's. Consequence once bit-manip is integrated: every Zbs/Zbb OP-IMM encoding (BSETI, BCLRI, BINVI, BEXTI, RORI, CLZ, …) is silently mis-executed as SLLI/SRLI by the I decoder if dispatch order ever lets it see them.
- MISC-MEM with funct3 ∉ {000, 001} (reserved) decodes as FENCE.
A DUT that (correctly) raises illegal-instruction on these will mismatch the model on every such stimulus. The decoder must reject all encodings outside the implemented set.

**2.4 Reserved compressed encodings accepted (rv32c).**
- `c.jr` with rs1=x0 is a reserved encoding; the model executes it as a jump to address 0 — confirmed.
- `c.lwsp` with rd=x0 is reserved; accepted — confirmed.
- `c.lui` with nzimm=0 is reserved; accepted (by inspection).
- C.SLLI/C.SRLI/C.SRAI with instruction bit 12 = 1 (shamt ≥ 32, reserved/NSE on RV32) execute with shamt masked to 5 bits (by inspection).
Positives: the all-zeros 16-bit pattern and C.ADDI4SPN with nzuimm=0 are correctly illegal; all quadrant-0/2 FP slots (C.FLW/C.FSW/…) correctly decode illegal for a no-F configuration.

**2.5 Verified correct (worth stating for confidence):** all I/S/B/U/J immediate extractors; all compressed immediate formats (CIW, CL/CS, CI, CI16SP, CLUI, CJ, CB, CLWSP/CSWSP); M funct codes; all 11 A-extension funct5 codes incl. the LR.W rs2=0 requirement; Zba (0010000/{010,100,110}); Zbb (ANDN/ORN/XNOR, CLZ/CTZ/CPOP/SEXT.B/SEXT.H via funct12, MIN/MAX family, ROL/ROR/RORI, ORC.B, REV8, RV32 ZEXT.H as pack-with-x0); Zbs (BSET/BCLR/BINV/BEXT and immediate forms); czero.eqz. Golden encodings (`addi`, `sub`, `bne`, `lw`, `sw`, `jal`, `c.addi sp,-16`, `c.li`, `c.jr ra`, `c.swsp`, `c.lwsp`) disassemble exactly as GNU as encodes them.

---

## 3. Execution correctness

**3.1 CRITICAL — C.JALR writes the link register before reading rs1.**
```cpp
case InstrType::C_JALR:
    regs.write(1, pc + 2);
    result.next_pc = regs.read(instr.rs1) & ~1u;   // rs1 may be x1!
```
`c.jalr ra` therefore jumps to pc+2 instead of the old return address — confirmed (from pc=0x100 with ra=0x200, next_pc came back 0x102). The 32-bit JALR path is correct (rs1 latched first); C.JALR must do the same.

**3.2 Undefined behavior in ROL/ROR/RORI for shamt=0.** `rs1 >> (32 - 0)` is a shift by 32 — UBSan fires (`riscv_zbb.hpp:324: shift exponent 32 is too large`). The subsequent `if (shamt == 0)` patch runs after the UB has occurred. It happens to produce the right value on current x86 codegen, but a reference model must not rely on UB. Use `(x >> s) | (x << ((32 - s) & 31))` guarded semantics or early-return.

**3.3 No instruction-address-misaligned exceptions.** JAL/JALR/taken branches never raise cause 0. With C enabled this is mostly moot (all targets are 2-byte aligned; JALR bit 0 is cleared per spec), but `CPUConfig` allows disabling C, in which case a `jal` with offset ≡ 2 (mod 4) must trap and does not.

**3.4 No load/store misaligned or access-fault modeling.** `SimpleMemory` silently performs byte-assembled misaligned accesses; a bus out-of-bounds throws a C++ `std::runtime_error` that escapes `CPU::step()` uncaught (confirmed, see 3.7) instead of becoming LOAD/STORE_ACCESS_FAULT. Whether the DUT supports misaligned accesses in hardware or traps, the model must implement the same, configurable policy; today it can do neither.

**3.5 A-extension exception plumbing.** Misaligned LR/SC/AMO returns `valid=false` with a text message and no cause code. Per spec these are address-misaligned (cause 4 for LR, cause 6 for SC/AMO) — the natural integration of `valid=false` would report illegal-instruction (cause 2). `rv32a::ExecResult` needs a `trap_cause`. Otherwise the AMO semantics themselves (all 11 instructions, SC success/failure register values, reservation set) are correct; note the single-address reservation-set granularity is a simplification that must match the DUT's LR/SC forward-progress behavior.

**3.6 Trap handling gaps (privileged layer):**
- `mtval` is never written (confirmed: stays 0 after EBREAK; for illegal-instruction it should typically hold the instruction bits, or a documented always-zero WARL policy matching the DUT).
- **No interrupt support whatsoever**: `mie`, `mip`, `mstatus.MIE` are storage only; nothing samples them, and there is no mechanism to assert timer/software/external interrupts. For a core with Zicsr this is a major functional hole.
- Vectored mode ignored: `next_pc = mtvec & ~3` unconditionally. Correct for synchronous exceptions, wrong for vectored interrupts (once they exist), and the mtvec mode field is not legalized (mode=2/3 are reserved WARL values).
- `minstret`/`mcycle` are incremented even when the instruction traps (confirmed) — an excepted instruction does not retire; `minstret` must not count it.
- `mstatus.MPP` is OR-ed in without clearing the field first (currently benign since it is always set to 11, but latent).
- `CPU::run()` terminates on any trap, which makes it impossible to run programs that use ecall/trap handlers.

**3.7 Fetch granularity.** `step()` always performs `bus.fetch32(pc)` even when the instruction turns out to be compressed. A 16-bit instruction in the last halfword of a memory region throws out of `step()` (confirmed). Correct behavior: fetch 16 bits, examine the op bits, and fetch the upper parcel only for 32-bit instructions — this also matters if fetches have side effects in the DUT's bus environment.

**3.8 CSR semantics (Zicsr is in the verification target, so these count heavily):**
- Accesses to unimplemented CSRs **do not trap** — reads return 0, writes materialize new map entries (confirmed with 0x7C0). Per spec, accessing a non-existent CSR raises illegal instruction. This inverts the expected behavior for the entire 4096-entry CSR space.
- No WARL legalization anywhere: `mepc` accepts bit 0 = 1 (confirmed: 0x1003 stored verbatim); `misa` accepts 0xDEADBEEF (confirmed); `mtvec`, `mstatus` (WPRI bits), `mcause` all store arbitrary values. CSR write/read-back tests will mismatch any reasonable hardware.
- S-mode CSRs (`sstatus`, `satp`, `stvec`, …) exist and are readable/writable in what is an M-only configuration — the DUT should trap on them.
- CSRRW with rd=x0 still performs the CSR read; the spec says it must not (matters for CSRs with read side effects). CSRRS/CSRRC with rs1=x0 correctly suppress the write.
- `CYCLE`/`INSTRET` shadows are maintained as separate registers updated by `step()`, `TIME`/`TIMEH` are never updated, and `mcounteren` gating is not modeled. A software write to `mcycle` is silently overwritten on the next step because `step()` recomputes from its own read-modify-write.
- `CSRFile::write()` invokes the write callback and then unconditionally also writes the backing store, so a callback that implements custom semantics is always overridden.

**3.9 Verified correct execution (for confidence):** all RV32I ALU, branch, load/store, LUI/AUIPC/JAL/JALR semantics (JALR clears bit 0; x0 writes suppressed; load sign/zero extension correct); the full M extension including divide-by-zero (-1 / dividend) and signed-overflow (0x80000000 / -1) special cases with no C++ UB; Zba; Zbs; Zbb semantics (CLZ/CTZ/CPOP/ORC.B/REV8/MIN/MAX/SEXT/ZEXT all correct); czero.eqz.

---

## 4. Opcode generators

- **Zicond opgen generates the wrong czero.nez encoding** (see 2.2) — generated stimulus exercises Zbb MINU on the DUT.
- **No Zicsr generator** (see 1.5).
- Round-trip health is otherwise good: 20,000 random opcodes per extension all decode as legal in the corresponding decoder, register/immediate fields are properly constrained (C generators respect nzimm≠0, rd≠x0/x2 for C.LUI, rs1≠x0 for C.JR/C.JALR, shamt 1–31, LR.W rs2=0, etc.).
- Coverage gaps (minor): `c.j`/`c.jal` offsets are generated as ±(0..2046), so the boundary −2048 is never produced and offset 0 (self-loop) can be; C.BEQZ/C.BNEZ similarly never hit −256; FENCE `fm` is always 0 (never FENCE.TSO) and pred/succ = 0 (a HINT) can be generated; generators produce only positive (legal) stimulus — for decoder verification you also want a documented source of reserved/illegal encodings.
- I-opgen JAL/branch offsets do cover the full spec ranges (±1 MiB, ±4 KiB). Encoding helpers (R/I/S/B/U/J bit placement) were verified correct.

---

## 5. Software-engineering / robustness (production-quality bar)

- Relies on transitive standard-library includes: `std::copy`/`std::fill` (riscv_common.hpp) and `std::min`/`std::max` (riscv_zbb.hpp) are used without `<algorithm>`, `snprintf` without `<cstdio>`. Compiles on current libstdc++, not portable.
- `SimpleMemory` has a move constructor that nulls `mem` but leaves `mem_size`/`base_addr` stale; any use of a moved-from object dereferences null. No move assignment. Prefer `std::vector<uint8_t>`.
- Bus exceptions propagate out of `step()` (see 3.7/3.4) — a reference model API should convert memory faults into architectural traps or a defined error status, never leak C++ exceptions mid-instruction with partial state updates already applied.
- Heavy duplication: five near-identical RNG classes and R/I-type encode helpers per file; two FENCE.I implementations (rv32i and zifencei). Duplication invites divergence.
- Fragile parallel arrays: each opgen's `generators[]` table must stay in lock-step with its `InstrType` enum and `instr_name[]` — no static_assert ties them together.
- Decoder claim-order is undefined: `is_csr_instruction`, `is_m_instruction`, `is_zbb_instruction`, etc. overlap (M vs OP, Zbs/Zbb OP-IMM vs SLLI/SRLI, Zicond-as-implemented vs Zbb MINU). Integration needs one authoritative dispatch with explicit priority, or better, a single unified decode.
- No test suite ships with the model. For sign-off as a verification reference, it should at minimum pass riscv-arch-test (RISCOF) for RV32IMC_Zicsr_Zifencei + Zba/Zbb/Zbs/Zicond and be spot-diffed against Spike or QEMU on random programs.

---

## 6. Prioritized fix list

**P0 — blocks use as a reference model**
1. Integrate A, Zba, Zbb, Zbs, Zicond, Zifencei into `CPU::step()`/`disasm()` with config enables; set MISA.A.
2. Fix czero.nez to funct7=0000111 / funct3=111 (decoder, executor dispatch, encoder, opgen).
3. Fix SYSTEM decode: exact-match ECALL/EBREAK, implement MRET (mstatus MIE←MPIE, MPIE←1, MPP←lowest supported mode, pc←mepc), everything else illegal.
4. Fix C.JALR operand-read ordering.
5. Reject all reserved/non-canonical encodings (funct7 checks in OP/OP-IMM/shifts, MISC-MEM funct3, C-extension reserved cases c.jr x0 / c.lwsp x0 / c.lui nzimm=0 / shamt bit 12).
6. CSR: trap on unimplemented CSRs; implement WARL legalization for mepc/mtvec/misa/mstatus/mcause; remove or trap S-mode and F CSRs; suppress read for CSRRW rd=x0.

**P1 — needed for meaningful trap/CSR verification**
7. Implement mtval, interrupt sampling (mie/mip/mstatus.MIE, vectored mtvec), correct minstret (no count on exception), configurable misaligned-access policy with correct causes (0/4/6), A-extension cause codes, and bus-fault→access-fault mapping. Fetch 16 bits first.
8. Fix the shift-by-32 UB in ROL/ROR/RORI.
9. Add a Zicsr opcode generator; fix c.j/c.jal boundary coverage.

**P2 — hardening**
10. Remove or quarantine the F/FC files; deduplicate encode/RNG helpers; add `<algorithm>`/`<cstdio>` includes; replace raw-pointer memory with `std::vector`; add static_asserts on generator tables; add a regression suite and riscv-arch-test/RISCOF sign-off.
