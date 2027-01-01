# TriCore LLVM Backend, LLD, Clang and LLDB

Branch: `tricore-backend`. Baseline: llvm/llvm-project `c781bd67e10836ebfcc866c0b656179a08cdc2a5`.
Requirements: `reqs/sss/*.sdoc`.

## Decisions

| # | Question | Decision |
|---|---|---|
| 1 | Port tricore-oss or write new? | New backend. tricore-oss is audited (TC-SYS-003) but not imported. |
| 2 | Architecture manuals | `reference/` vol 1 and vol 2 are 0-byte files. Infineon answers command-line downloads with HTTP 202 and no body. Needed from a browser. |
| 3 | Cores | Every core the references document. See "Core research". |
| 4 | Chip names | Exact names, plus a family name where it covers every documented member. |
| 5 | No CPU given | Error (TC-SEL-003). |
| 6 | ABI | EABI v2.3 in `reference/`. |
| 7 | GNU tools | Build and run as an external oracle. No GPL source is copied (TC-CM-001, TC-CM-002). |
| 8 | Emulator | QEMU TriCore from the Ubuntu package. |
| 9 | distcc | All usable hosts. See "Build". |
| 10 | Branch | `tricore-backend`. |
| 11 | Order | MC, codegen, LLD, Clang, DSP/runtime, and LLDB with Python. |
| 12 | Hardware | None yet. A SIL is being built. Hardware requirements stay open. |

## Core research

| Core | Evidence in `reference/` | Disposition |
|---|---|---|
| TC1.6.2P | All TC3xx user manuals and datasheets, `tc3xxx.html` | Implement first |
| TC1.3 | EABI v2.3 only: ABI, `e_flags`, relocations | ABI known, no ISA text. Gated off until ISA evidence exists |
| TC1.3.1, TC1.6, TC1.6.1 | GNU toolchains only | No manufacturer document. Gated off |
| TC1.8 | GNU toolchains and TC4xx example code only | No manufacturer document. Rejected |

TC-SYS-001 limits the target to TC1.6.2. Enabling another core needs a requirement change first.

Family aliases `tc32x`, `tc33x`, `tc35x`, `tc36x`, `tc37x`, `tc38x`, `tc39x` are accepted because each family manual names TC1.6.2P for the whole family. `tc3xx` is rejected (TC-NAME-007) because it would also cover undocumented TC3Ex parts.

## Encoding evidence rule

No document in `reference/` lists opcodes. Until vol 2 is available:

1. Field layouts for relocatable formats come from EABI v2.3 section 4.4.1.
2. Opcode values are observed from the output of the GNU assembler, run as a black box, and recorded in an inventory with status `UNVERIFIED`.
3. An entry becomes `VERIFIED` only against vol 2. Gates G0 and G1 stay open until then (DEC-002, TC-QLF-001).

## Build

Release with assertions, `ccache` in front of `distcc`. `10.0.0.59` compiles correctly with the matching GCC 15.2 and clang 21.1.8. `10.0.0.20` is excluded: clang jobs fail and its GCC rejects the GCC 15 headers. Single object files are built to lint each edit; full builds only at milestones.

## TODO

- [x] Save this plan to `plans/` and commit it
- [ ] Build script: ccache, distcc, single-object lint
- [x] Build GNU binutils as the external oracle (gas, objdump, readelf from the 11.3.0 tree; no linker or GCC yet)
- [x] Triple `tricore`, ELF machine, relocations, `e_flags` (EABI v2.3 values)
- [ ] `e_flags` value for TC1.6.2. GNU emits 0x00100000; the EABI v2.3 does not list it (TC-ELF-002)
- [x] Target parser with core, chip and family registry
- [ ] Register model and instruction formats
- [ ] Instruction inventory with evidence status
- [ ] MC: emitter, printer, parser, disassembler, fixups, ELF writer
- [ ] Codegen: calling convention, frame lowering, selection, branch relaxation
- [ ] LLD: relocations, range checks, flag merge
- [ ] Clang: target info, driver, `-march`, `-mcpu`, `-mabi`, builtins
- [ ] compiler-rt builtins
- [ ] DSP, FPU and atomic operations
- [ ] LLDB: ArchSpec, ABI plugin, register context, CSA unwind, Python enabled
- [ ] QEMU execution tests and differential tests
