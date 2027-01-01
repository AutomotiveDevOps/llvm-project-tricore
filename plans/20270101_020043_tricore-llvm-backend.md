# TriCore LLVM Backend, LLD, Clang and LLDB

Branch: `tricore-backend`. Baseline: llvm/llvm-project `c781bd67e10836ebfcc866c0b656179a08cdc2a5`.
Requirements: `reqs/sss/*.sdoc`.

## Decisions

| # | Question | Decision |
|---|---|---|
| 1 | Port tricore-oss or write new? | New backend. tricore-oss is audited (TC-SYS-003) but not imported. |
| 2 | Architecture manuals | Volume 2 (TC1.6.2 Instruction Set, V1.2.2, 2020-01-15) is in `reference/`. Volume 1 is still a 0-byte file and is needed from a browser for core registers, context management, traps and protection. |
| 3 | Cores | Every core the references document. See "Core research". |
| 4 | Chip names | Exact names, plus a family name where it covers every documented member. |
| 5 | No CPU given | Error (TC-SEL-003). |
| 6 | ABI | EABI v2.9 (2014-06) in `reference/`. It replaces v2.3; the relocation numbers are the same. |
| 7 | GNU tools | Build and run as an external oracle. No GPL source is copied (TC-CM-001, TC-CM-002). |
| 8 | Emulator | `tricore-sim` of the project tricore-rs. It replaces QEMU, by decision of the user on 2027-01-01. |
| 9 | distcc | All usable hosts. See "Build". |
| 10 | Branch | `tricore-backend`. |
| 11 | Order | MC, codegen, LLD, Clang, DSP/runtime, and LLDB with Python. |
| 12 | Hardware | None yet. A SIL is being built. Hardware requirements stay open. |

## Core research

| Core | Evidence in `reference/` | Disposition |
|---|---|---|
| TC1.6.2P | Architecture manual volume 2, all TC3xx user manuals and datasheets | Implement first |
| TC1.3 | EABI v2.9 only: ABI, `e_flags`, relocations | ABI known, no ISA text. Gated off until ISA evidence exists |
| TC1.3.1, TC1.6, TC1.6.1 | GNU toolchains only | No manufacturer document. Gated off |
| TC1.8 | GNU toolchains and TC4xx example code only | No manufacturer document. Rejected |

TC-SYS-001 limits the target to TC1.6.2. Enabling another core needs a requirement change first.

Family aliases `tc32x`, `tc33x`, `tc35x`, `tc36x`, `tc37x`, `tc38x`, `tc39x` are accepted because each family manual names TC1.6.2P for the whole family. `tc3xx` is rejected (TC-NAME-007) because it would also cover undocumented TC3Ex parts.

## Encoding evidence rule

The source of every encoding is architecture manual volume 2, V1.2.2.

1. `llvm/utils/TriCore/extract_isa.py` reads the text of the PDF and writes the inventory, one row per encoding form (TC-ISA-004). The PDF itself is not committed.
2. The TableGen instruction definitions are generated from the inventory (TC-ISA-006).
3. The GNU assembler and disassembler run as a black box and are an independent check, because the encodings do not come from them (TC-QLF-001).
4. A row is `VERIFIED` when the manual and the GNU tools agree on it. It is `MANUAL` when only the manual states it.

First result: 831 forms, no overlapping encodings, and no difference in the bits against the GNU disassembler for 12 random words per form.

## Linker rules

| Subject | Rule |
|---|---|
| `e_flags` | V1.2, V1.3, V1.3.1, V1.6, V1.6.1 and V1.6.2 combine to the newest (EABI 4.1.3). The reserved value, PCP, mixed bits and unknown bits are errors. An object without code may have 0. |
| Relocations | 0 to 17 of EABI v2.9. The PCP relocations (25 to 29) do not apply to TC1.6.2 and are errors. |
| GNU numbers | GNU as gives 13 to 15 other meanings than the EABI and uses numbers that the EABI does not list. Unlisted numbers are errors. For the A1, A8 and A9 relocations, the base register in the instruction has to match, which refuses the GNU uses seen so far (DEC-003). |
| Base registers | A0 is `_SMALL_DATA_`. A1 is `_LITERAL_DATA_`, or `_SMALL_DATA2_` as in GNU ld. A8 and A9 are `_SMALL_DATA3_` and `_SMALL_DATA4_` as in GNU ld. The linker defines only the first two. It never changes the register (EABI 4.4.3 is optional). |
| Far calls | Relative, then absolute, then a 10-byte thunk through A12 (EABI 2.5.2). FCALL never uses a thunk, because it does not save A12. |
| Refused | `-shared`, `-pie`, shared objects, thread-local and ifunc symbols (TC-LD-011). |

## Clang rules

GCC 11.3.1 from `reference/`, built out of tree, is the black-box oracle. Where GCC and the EABI differ, the EABI decides.

| Subject | Rule |
|---|---|
| CPU | `-mcpu=` or `-march=`, no default. Macros: `__tricore__`, `__TC162__`, `__TC162P__` and the chip or family name. |
| Structures | More than 1 byte gives at least 2-byte alignment (EABI 2.1.4.2). |
| Bit-fields | The width sets the alignment (EABI 2.1.4.3). GCC uses the declared type for widths of exactly 8 and 16. Plain integer fields are unsigned in C. |
| Enumerations | 1, 2 or 4 bytes, sized as signed (EABI 2.1.1). GCC uses 4 bytes. The type is unsigned without a negative value, as in GCC, so that narrow bit-fields hold every value. |
| `size_t`, `ptrdiff_t` | `unsigned long` and `long` as in GCC, because the EABI does not give them and C++ names depend on them. |
| Arguments over 64 bits | The address of the object, and the callee copies it. GCC agrees, also for `_Complex double` and vectors. |
| Linker | `ld.lld`. No chip selects a linker script or startup file (TC-SEL-014). |

## Runtime rules

- One builtins archive for all chips, from the generic C sources. No 128-bit integer and no quad precision, because the ABI has neither type.
- `atomic.c` stays out: an interrupt handler could wait forever for a lock of the code that it interrupted, and the locks would have to be in non-cached memory. Atomic functions for 8 bytes are an external contract (TC-RT-006).
- `__clear_cache` and the exception personality stay out, so that a use is a link error and not a trap.
- `abort` is the only symbol that the archive needs. Startup code is not part of it (TC-RT-007).
- `llvm/utils/TriCore/check_runtime_symbols.py` must pass for the built archive (TC-RT-001).

## FPU, atomic and DSP rules

| Subject | Rule |
|---|---|
| Single precision | The FPU, unless `-msoft-float`. Values stay in data registers and the ABI is the same (TC-EXT-005). Double precision uses the library. |
| Denormals | Arithmetic flushes and CMP.F does not (volume 2, 3.2). Clang therefore uses a dynamic denormal mode for single precision. Standard LLVM rewrites such as `x * 1.0` to `x` stay. |
| Contraction | MADD.F and MSUB.F round once. They follow `-ffp-contract`. |
| Atomic widths | 1, 2 and 4 bytes, lock-free, with CMPSWAP.W, SWAP.W and SWAPMSK.W on the aligned word. 8 bytes call the program's functions. |
| Memory order | DSYNC before a release, after an acquire, and both for sequentially consistent (TC-EXT-010). Shared objects must be in non-cached memory. |
| DSP | Generic lowering for MADD/MSUB with a 64-bit sum, EXTR, INSERT and saturation. 240 builtins generated from the inventory by `gen_dsp_builtins.py`. PACK has none, because it reads PSW.C. |
| Evidence | The results of all 240 DSP builtins match the operation text of volume 2 on the simulator. QSEED.F is checked for special values only (TC-QLF-016). |
| Later | The LOOP instruction (TC-CG-015), vectorization to packed types, and atomic stress tests on several cores (TC-EXT-012). |

## LLDB rules

| Subject | Rule |
|---|---|
| Transport | GDB remote only. The register description comes from the stub, with a built-in order if it sends none. |
| Backtrace | `ArchitectureTriCore` reads the CSA list from PCXI (volume 1, chapter 4) and replaces the unwind plan of every frame. `.debug_frame` supplies only the CFA. |
| Interrupts and traps | If no call instruction precedes the return address, the frame above is interrupted code, and its PC is exact. Lower contexts in the list belong to the handler. |
| Frame identity | A call does not move the stack, so frames can share a CFA. The CSA address is part of `StackID`, and equal CFAs do not end a backtrace. |
| Damaged lists | The backtrace ends if the list returns to the same CSA within four steps. Longer loops end at the maximum backtrace depth. |
| Function calls | Not available in expressions, because RET needs a context that only CALL saves (TC-ABI-017). |
| Python | On, with SWIG 4. |
| Register order | The built-in order is that of the stubs of tricore-sim and QEMU 10.2.1. |

## Interrupt and trap handlers

An interrupt and a trap save only the upper context (volume 1, 5.1.3 and 6.2.5). Something must save the lower context with SVLCX or BISR, and RSLCX must restore it before RFE. The attribute says who saves it.

| Attribute | Entry | Parameter | Use |
|---|---|---|---|
| `interrupt_handler` | Nothing. The code at the vector has saved the lower context. | None, or one integer in D4 | The convention of GCC and iLLD, whose vectors contain SVLCX |
| `tricore_interrupt` | SVLCX | None | A vector that only jumps |
| `tricore_interrupt(N)` | BISR N, which also enables interrupts at priority N | None | Nested interrupts |
| `tricore_trap` | SVLCX, then D15 to D4 | None, or the TIN | A trap vector that only jumps |

- Each of them ends with RSLCX and RFE, returns `void`, is never inlined or discarded, and cannot be called directly (TC-ABI-012).
- `interrupt` is an error. In GCC it returns with `ji %a11` to code at the vector, which neither RET nor RFE can replace.
- The compiler makes no vector tables. Their addresses depend on BIV, BTV and the linker script.
- FCU traps cannot return, because no context was saved (volume 1, 6.1.5).
- Result: `check_handlers.py`, seeds 0 to 19, and 200 to 209 with `-flto`, at four levels: 8,170 interrupts and 12,352 traps, no failure. Handlers that do not save the lower context fail the test.

## Execution tests

| Subject | Rule |
|---|---|
| Simulator | `tricore-sim` of tricore-rs, commit `c8e15f0`, board KIT_A2G_TC375_LITE. It is built in `build/tricore-rs`. |
| Start | `llvm/utils/TriCore/sim/crt0.S` and `tc375.ld`. The exit code is the result of `main`, or the trap class and TIN. |
| Oracle | The same C on the host. `run_differential.py` can add GCC, to separate errors of Clang from errors of the simulator (TC-QLF-002). |
| Programs | Reproducible from a seed (TC-QA-007). |
| DSP | `check_dsp_builtins.py` translates the operation text of volume 2. The manual has errors in the text of EQ.W (`?` for `:`) and EQANY.H (one halfword twice). The description of the instruction decides. |
| Handlers | `check_handlers.py` requests interrupts from the interrupt router (SRC_GPSR00) at random instructions. Traps come from SYSCALL. |
| Result | C: seeds 1000 to 10999 at two levels, 20,000 runs. Float: seeds 100 to 1599 at three levels, 4,392 runs. GCC and Clang: seeds 30000 to 30199, 338 runs, and 62 GCC programs with an undefined result. DSP: 240 builtins, 240,000 results. No mismatch. |
| Stack | Seed 9541 first overflowed the 240 KB data memory, because its arrays need 276 KB. The generator now limits them to 180 KB. The 231 programs of the C run that this changed were run again. |
| GCC | GCC 11.3.0 uses EXTR.U with position + width > 32, which volume 2 leaves undefined. The simulator stops there. Clang does not do this. |
| Not covered | Several CPUs, caches, memory protection, timing and peripherals. They need the SIL or hardware (TC-HW-012). The simulator was never compared with hardware. |

## Build

`llvm/utils/TriCore/build.py` configures, builds and checks single files.

| Subject | Rule |
|---|---|
| Configuration | Release with assertions, in `build/llvm`. Without precompiled headers, which `distcc` cannot send. |
| Compiler | clang 21 for a new build folder. The hosts give the same code with it, while their GCC 15 packages differ. An existing folder keeps its compiler. |
| Hosts | `ccache` in front of `distcc`. Each run tests each host with a small C++ file and leaves out a host that fails. |
| Local jobs | A quarter of the CPUs compile here, because this computer preprocesses for all hosts. |
| Each edit | `build.py lint FILE` compiles one object on this computer, because clang gives false warnings for the preprocessed source that `distcc` sends. It reports warnings as failures and checks the format of the changed lines. |
| Milestones | `build.py build` |

## TODO

- [x] Save this plan to `plans/` and commit it
- [x] Build script: ccache, distcc, single-object lint
- [x] Interrupt and trap handlers: backend, Clang attributes, execution tests
- [x] Build GNU binutils as the external oracle (gas, objdump, readelf from the 11.3.0 tree; no linker or GCC yet)
- [x] Triple `tricore`, ELF machine, relocations, `e_flags` (EABI v2.3 values)
- [x] `e_flags` value for TC1.6.2: EABI v2.9 lists EF_TRICORE_V1_6_2 as 0x00100000, and GNU emits the same (TC-ELF-002)
- [x] Target parser with core, chip and family registry
- [x] Register model and instruction formats
- [x] Instruction inventory with evidence status
- [x] MC: emitter, printer, parser, disassembler, fixups, ELF writer
- [x] Codegen: calling convention, frame lowering, selection, branch relaxation
- [x] LLD: relocations, range checks, flag merge
- [x] Clang: target info, driver, `-march`, `-mcpu`, `-mabi`, builtins
- [x] compiler-rt builtins
- [x] DSP, FPU and atomic operations
- [x] LLDB: ArchSpec, ABI plugin, register context, CSA unwind, Python enabled
- [x] QEMU execution tests and differential tests
- [x] Execution tests on tricore-sim instead of QEMU
