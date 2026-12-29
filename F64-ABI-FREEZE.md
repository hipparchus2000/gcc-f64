# F64 ABI — freeze candidate v0.1

29 December 2026. Status: **candidate for Jeff's approval, not yet
frozen.** Nothing here invents a new ABI: it records the ABI already
in use by the clang/rv2f64 C path and the Cranelift Rust backend, and
lists the items that must be decided before a GCC backend or a Linux
`arch/f64` port can be built against it. Source: C-compiler
feasibility report and F64 Linux audit, both 29 Dec 2026.

## Already in use (proposed frozen)

- Data model LP64, little-endian, soft-float C path
  (`-march=rv64ima_zicsr_zifencei -mabi=lp64` via clang today).
- Integer registers/ABI identical to RV64 lp64: a0–a7 arguments,
  a0/a1 return, s0–s11 callee-saved, 16-byte stack alignment.
  Integer C↔Rust interop should work on this basis; untested —
  a gate, not a claim.
- No compressed instructions, no vector. Permanent design choice.
- Supervisor CSRs, trap causes and Sv39-style paging share RISC-V
  numbering/layout, with known deltas (sstatus bit positions,
  inverted SPP polarity, ptbr encoding vs satp) recorded in the
  Linux audit. No machine mode, no SBI: supervisor kernel uses
  F64 timer/PLIC directly.

## Must decide before backend work (Jeff)

1. **Hard-FP ABI.** C soft-float passes double in integer regs;
   Cranelift Rust passes FP in v8–v15. RV64D has 12 callee-saved FP
   regs, F64 ABI froze 8. Options: renumber, reserve with -ffixed-,
   or change ABI. Estimated +3–6 sessions after decision.
2. **va_list and aggregate classification.** Currently unfrozen and
   divergent from C practice (FP varargs no-promotion); printf is
   first user. Freeze to RV64 psABI rules or document divergence.
3. **ELF identity.** e_machine currently borrowed EM_RISCV. Private-
   use value initially; relocations for GOT/PLT/TLS do not exist
   yet (flat, non-PIC today). Decide relocation numbering before
   binutils work.
4. **DWARF/unwind** register numbering, and long double definition.
5. **TLS model** (initial-exec only is enough for static musl).

## Gate

ABI v1.0 is frozen when Jeff approves items 1–5 in
DECISIONS-SETTINGS.md. No GCC backend code before that; the
12 Jan 2027 Linux translator experiment does not need it.
