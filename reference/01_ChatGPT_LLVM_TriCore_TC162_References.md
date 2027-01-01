# LLVM TriCore TC1.6.2 / TC3xx Reference Register

**Revision:** 0.1.0  
**Date:** 2027-01-01  
**Companion:** `LLVM_TriCore_TC162_SRS.md`  
**Scope:** TC1.6.2 ISA, TC1.6.2P implementation, TC3xx devices, Clang/LLVM/LLD/compiler-rt, embedded ABI, hardware validation and independent test oracles.

## 1. Use and authority

The IDs R01–R20 below retain the identifiers in the SRS. Suffixes identify individual documents within those groups. Treat the architecture manual, applicable implementation documentation, EABI, and device/stepping errata as primary technical sources. Compiler manuals and existing software implementations are informative and independent verification oracles, not a substitute for normative specifications. Do not infer optional ISA extensions from the generic architecture manual alone. Where documents conflict, record a reviewed disposition before accepting a requirement or test.

Access status: **Opened** = source or PDF accessible to the research tool; **Indexed** = publisher links or indexed PDF pages confirmed, full download not independently verified; **Restricted** = vendor login/access approval may be needed; **Repository** = source project or documentation landing page, not a pinned revision. Public access does not imply an open redistribution license.

## 2. Primary ISA, ABI and processor implementation references

| ID | Reference | Access | Purpose |
|---|---|---|---|
| R01 | [TriCore TC1.6.2 Core Architecture Volume 1](https://www.infineon.com/assets/row/public/documents/10/44/infineon-aurix-architecture-vol1-usermanual-en.pdf), V1.2.2, 2020-01-15, 206 pages | Opened; cover verified | Registers, CSA, PSW, memory model, exceptions, FPU, system instructions |
| R02 | [TriCore TC1.6.2 Instruction Set Volume 2](https://www.infineon.com/assets/row/public/documents/10/44/infineon-aurix-architecture-vol2-usermanual-en.pdf), V1.2.2, 2020-01-15 | Indexed; full PDF fetch failed | Normative instruction encodings, semantics, operand constraints, optional extensions |
| R02-M | [Volume 2 alternate PDF mirror](https://www.y-ic.se/datasheet/2c/TC3E7QF192F300SAAKXUMA1.pdf) | Indexed; compare revision and hash | Alternate retrieval path for R02 |
| R03 | [TriCore EABI v2.9, V1.3x and V1.6x architectures](https://www.infineon.com/assets/row/public/documents/10/44/infineon-tc2xx-eabi-usermanual-en.pdf), 2014-06, 39 pages | Opened; cover and change history verified | Primary ABI baseline; includes TC1.6.2 ELF flag, data types, sections, relocation and calling-convention rules |
| R03-H | [TriCore EABI v2.3](https://www.audentia-gestion.fr/Infineon/PDF/TriCore_EABI_v2_3.pdf), 2007-02; [official landing page](https://www.infineon.com/gated/tricore-eabi-v2-3_2fba8350-4e57-4548-85de-0b8a9b058ddc) | Historical mirror / restricted landing page | Legacy compatibility only; superseded as initial baseline by R03 |
| R04 | [TC3xx CPU Subsystem](https://documentation.infineon.com/aurixtc3xx/docs/dex1702559585636) | Opened/indexed HTML | TC1.6.2P processor implementation, pipeline, cache and timing characteristics |
| R04-CWG | [TriCore Compiler Writer's Guide](https://www.infineon.com/gated/inf0010-v1-4dec2003-1_36b52f97-7962-40a1-90bb-c978a3abbbf2), v1.4, Dec 2003; [mirror](https://www.manualslib.com/manual/1206763/Infineon-Technologies-Tricore-Compiler.html) | Restricted / indexed mirror | Instruction selection, register allocation, short instructions, packed arithmetic; historical pipeline guidance must not be assumed valid for TC1.6.2P |
| R04-DSP1 | [DSP Optimization Guide Part 1: Instruction Set](https://www.infineon.com/gated/infineon-sj1001366_a45da076-c42b-44f4-8008-5d0c0118a90e); [PDF mirror](https://device.report/m/395eb7d0b9d8572390f5539818e63e9b3a38c382e11645525b06962b3db27b73.pdf) | Restricted / indexed mirror | DSP idioms, fixed-point and packed instructions |
| R04-DSP2 | [DSP Optimization Guide Part 2: Routines](https://www.infineon.com/gated/infineon-sj2004284_0129b4b9-7562-4a1e-8d91-28528be731d5); [mirror](https://manualzz.com/doc/9367223/infineon-technologies-processor-dsp-optimization-guide-us...) | Restricted / indexed mirror | DSP kernels and optimization examples |
| R04-DSP-NEW | [Infineon discussion identifying newer DSP guides v1.2, August 2021](https://community.infineon.com/t5/AURIX/Tricore-1-6-2-Pipeline-Commands-cycles-count-description/td-p/953569) | Restricted actual documents; community pointer | Request both updated parts via myICP; confirm revision |
| R04-FPU | [FPU activation on AURIX](https://community.infineon.com/t5/Knowledge-Base-Articles/AURIX-MCU-FPU-activation-in-the-TriCore-CPU/ta-p/339829) | Indexed HTML | Supplementary FPU integration guidance |
| R04-OLD1 | [TC2xx architecture Volume 1](https://www.infineon.com/assets/row/public/documents/10/44/infineon-tc2xx-architecture-vol1-usermanual-en.pdf) | Indexed | Earlier ISA comparison only |
| R04-OLD2 | [TC2xx architecture Volume 2 links](https://community.infineon.com/t5/AURIX/Aurix-Instruction-Set/td-p/317562) | Indexed | Earlier ISA comparison only |
| R04-NEXT | [TC4xx / TC1.8 architecture manual index](https://documentation.infineon.com/aurixtc4xx/docs/ffx1718002469287) | Indexed | Later ISA comparison; negative tests for unsupported instructions |

## 3. TC3xx device manuals (R05, R06)

Publisher [master user-manual index](https://documentation.infineon.com/aurixtc3xx/docs/qmd1702366622648), [datasheet and addendum index](https://documentation.infineon.com/aurixtc3xx/docs/nho1702366509393), [product portfolio](https://www.infineon.com/products/microcontroller/32-bit-tricore/aurix-tc3xx), [TC3xx platform overview](https://documentation.infineon.com/aurixtc3xx/docs/tjo1702364009277).

| ID | Family | Document | Access |
|---|---|---|---|
| R05-01 | All TC3xx | [User Manual Part 1](https://www.infineon.com/assets/row/public/documents/10/44/infineon-aurix-tc3xx-part1-usermanual-en.pdf) | Indexed |
| R05-02 | All TC3xx | [User Manual Part 2](https://www.infineon.com/assets/row/public/documents/10/44/infineon-aurix-tc3xx-part2-usermanual-en.pdf) | Publisher link; full fetch failed |
| R05-32-33 | TC32x / TC33x (TC334) | [Device appendix](https://www.infineon.com/assets/row/public/documents/10/44/infineon-tc33x-tc32x-aa-step-usermanual-en.pdf) | Opened; 575 pages |
| R05-33EXT | TC33xEXT | [Device appendix](https://www.infineon.com/assets/row/public/documents/10/44/infineon-tc33xext-a-step-usermanual-appendix-usermanual-en.pdf) | Opened; 457 pages |
| R05-35 | TC35x | [Device appendix](https://www.infineon.com/assets/row/public/documents/10/44/infineon-tc35x-a-step-usermanual-appendix-usermanual-en.pdf) | Opened; 513 pages |
| R05-36 | TC36x | [Device appendix](https://www.infineon.com/assets/row/public/documents/10/44/infineon-aurix-tc36x-usermanual-en.pdf) | Opened; 756 pages |
| R05-37 | TC37x (TC375) | [Device appendix](https://www.infineon.com/assets/row/public/documents/10/44/infineon-aurix-tc37x-usermanual-en.pdf) | Opened; 864 pages |
| R05-37EXT | TC37xEXT | [Device appendix](https://www.infineon.com/assets/row/public/documents/10/44/infineon-aurix-tc37xext-usermanual-en.pdf) | Opened; 918 pages |
| R05-38 | TC38x | [Device appendix](https://www.infineon.com/assets/row/public/documents/10/44/infineon-aurix-tc38x-usermanual-en.pdf) | Opened; 1082 pages |
| R05-39 | TC39x-B | [Device appendix](https://www.infineon.com/assets/row/public/documents/10/44/infineon-aurix-tc39x-usermanual-en.pdf) | Opened; 1159 pages |
| R06 | All listed families | [Datasheets and addenda](https://documentation.infineon.com/aurixtc3xx/docs/nho1702366509393) | Opened index; eight family rows, two downloads per row |

Do not treat this list as the definitive ordering-code registry. Obtain missing variants (including TC38xEXT, TC3Ax and TC3Ex where applicable), exact stepping and derivative information from the vendor's device product pages or myICP before enabling aliases. Device-specific addresses, core counts, package options and errata must be established independently.

## 4. Device errata (R07)

[Official errata index](https://documentation.infineon.com/aurixtc3xx/docs/riq1721378088453), page last updated 2026-05-11. The direct URLs below are published by Infineon; individual PDF retrieval failed through the research tool, so use the index if necessary. The listed revisions are the stepping designations, not the errata document revision numbers. Check the exact silicon stepping on each board.

| ID | Family/stepping | PDF |
|---|---|---|
| R07-32-33 | TC32x/TC33x AA; also linked for TC33xEXT | [Errata](https://www.infineon.com/assets/row/public/documents/10/52/infineon-tc33x-tc32x-aa-step-erratasheet-erratasheet-en.pdf) |
| R07-35 | TC35x AB | [Errata](https://www.infineon.com/assets/row/public/documents/10/52/infineon-tc35x-ab-step-erratasheet-erratasheet-en.pdf) |
| R07-36 | TC36x AA | [Errata](https://www.infineon.com/assets/row/public/documents/10/52/infineon-aurix-tc36x-aa-step-erratasheet-en.pdf) |
| R07-37 | TC37x AA | [Errata](https://www.infineon.com/assets/row/public/documents/10/52/infineon-aurix-tc37x-aa-step-erratasheet-en.pdf) |
| R07-37EXT | TC37xEXT AB | [Errata](https://www.infineon.com/assets/row/public/documents/10/52/infineon-aurix-tc37xext-erratasheet-en.pdf) |
| R07-38 | TC38x AE | [Errata](https://www.infineon.com/assets/row/public/documents/10/52/infineon-aurix-tc38x-ae-step-erratasheet-en.pdf) |
| R07-39 | TC39x BD | [Errata](https://www.infineon.com/assets/row/public/documents/10/52/infineon-aurix-tc39x-bd-step-erratasheet-en.pdf) |

The same index links **ReqIF ZIPs** for each listed family/stepping. They require promoted myInfineon/myICP access. These are particularly valuable for machine-readable errata traceability. Never assume a shared ZIP or PDF applies to every derivative or historical stepping without verification.

## 5. Startup, runtime, functional safety and hardware validation (R16, R18)

| ID | Reference | Use |
|---|---|---|
| R16-BOOT | [AP32381 TC3xx startup and initialisation](https://documentation.infineon.com/aurixtc3xx/docs/nyb1710229964455) | Boot firmware, vector tables, CSA and initialization |
| R16-SAFETY | [AN1200 FuSa in a Nutshell](https://documentation.infineon.com/aurixtc3xx/docs/kbq1745576121130) | Safety software mechanisms and temporal protection |
| R16-AN0029 | [AN0029 TC375 Safety Lite Kit application development](https://www.infineon.com/assets/row/public/documents/10/42/infineon-safe-application-development-for-aurix-tc375-safety-litekit-applicationnotes-en.pdf) | Startup and hardware test fixture |
| R16-APP | [Public TC3xx application notes](https://documentation.infineon.com/aurixtc3xx/docs/fgh1717131927876) | Full public application-note catalog |
| R16-REQ | [On-request application notes](https://documentation.infineon.com/aurixtc3xx/docs/vso1717132280270) | AN0024 MTU, AN0033 access latency and other restricted items |
| R16-TOOLS | [TC3xx tools and software](https://documentation.infineon.com/aurixtc3xx/docs/sih1702364171562) | Startup/checker/boot software resources |
| R16-TRAIN | [TC3xx system architecture training PDF](https://www.infineon.com/assets/row/public/documents/10/56/infineon-aurix-tc3xx-system-architecture-training-en.pdf) | Informative overview |
| R16-334 | [TC334 Lite board manual PDF](https://www.infineon.com/assets/row/public/documents/10/44/infineon-aurix-tc334-lite-kit-usermanual-en.pdf); [board page](https://www.infineon.com/evaluation-board/KIT-A2G-TC334-LITE) | Primary single-core hardware test fixture |
| R16-375 | [TC375 Lite board manual PDF](https://www.infineon.com/assets/row/public/documents/10/44/infineon-aurix-tc375-lite-kit-usermanual-en.pdf); [board page](https://www.infineon.com/evaluation-board/KIT-A2G-TC375-LITE) | Primary multicore hardware test fixture |
| R16-SB | [TC375 ShieldBuddy manual](https://www.infineon.com/assets/row/public/documents/10/44/infineon-shieldbuddytc375-usermanual-en.pdf) | Alternative board |
| R16-KITS | [All TC3xx development kit manuals](https://documentation.infineon.com/aurixtc3xx/docs/nmq1702364076336) | Additional test hardware |
| R16-ILLD | [Infineon TC3xx iLLD](https://github.com/Infineon/illd_release_tc3x) | Register definitions, startup, linker scripts, intrinsic usage; inspect license |
| R16-EX | [Infineon AURIX examples](https://github.com/Infineon/AURIX_code_examples) | Peripheral and multicore tests; inspect license |
| R16-CMAKE | [TC334 GCC CMake sample](https://github.com/NoMore201/aurix-cmake-code-sample) | Independent blink/startup fixture |
| R18 | [ISO 26262-8:2018](https://www.iso.org/standard/68390.html) | Informative tool confidence/qualification context; paid standard; no certification claim |

## 6. External compiler and execution oracles (R13–R15)

| ID | Reference | Purpose |
|---|---|---|
| R13 | [NoMore201 GCC toolchain](https://github.com/NoMore201/tricore-gcc-toolchain); [releases](https://github.com/NoMore201/tricore-gcc-toolchain/releases); [documentation](https://nomore201.github.io/tricore-gcc-toolchain/) | Independent C/C++ reference, assembler, linker, runtime and debugger |
| R13-GCC | [NoMore201 GCC source](https://github.com/NoMore201/tricore-gcc) | Compare generated code and ABI behavior |
| R13-BIN | [NoMore201 binutils/GDB](https://github.com/NoMore201/tricore-binutils-gdb) | Assembler encoding, ELF relocations, debugger conventions |
| R13-EE | [EEESlab GCC toolchain 11.3](https://github.com/EEESlab/tricore-gcc-toolchain-11.3.0) | Independent version baseline |
| R13-EE-BIN | [EEESlab binutils/GDB](https://github.com/EEESlab/tricore-binutils-gdb) | GNU ELF and relocation oracle |
| R13-NEWLIB | [EEESlab Newlib](https://github.com/EEESlab/tricore-newlib-cygwin) | Runtime compatibility |
| R13-IFX | [Infineon AURIX GCC](https://softwaretools.infineon.com/tools/com.ifx.tb.tool.aurixgcc) | Vendor-distributed compiler; audit component licenses |
| R13-HT | [HighTec documentation](https://docs.hightec-rt.com/) | Commercial behavior and toolchain conventions |
| R13-TASK | [TASKING TriCore documentation](https://www.tasking.com/docs/tricore) | Commercial compiler/assembler/linker language conventions |
| R14 | [tricore-oss organization](https://github.com/tricore-oss); [LLVM fork](https://github.com/tricore-oss/llvm-project); [build system](https://github.com/tricore-oss/tricore-toolchain) | Audit potential existing implementation |
| R14-RUST | [tricore-oss Rust](https://github.com/tricore-oss/rust) | Future Rust target integration |
| R14-LIBC | [tricore-oss Picolibc](https://github.com/tricore-oss/picolibc) | Bare-metal library integration |
| R14-DBG | [tricore-oss OpenOCD](https://github.com/tricore-oss/openocd) | Experimental debug/programming support |
| R14-OLD | [FTCT](https://github.com/HeidiWindkraft/free_tricore_toolchain) | Historical LLVM-related implementation; audit before reuse |
| R15 | [QEMU TriCore CPU target](https://github.com/qemu/qemu/tree/master/target/tricore) | Execution semantics oracle, not necessarily full device coverage |
| R15-CAP | [Capstone](https://github.com/capstone-engine/capstone) | Independent disassembly |
| R15-NYX | [Nyxstone TriCore GCC](https://github.com/emproof-com/NyxstoneTricoreGCC) | GNU-based assembler/disassembler bindings; not independent of binutils |

GPL implementations may be used as external verification tools. Do not copy GPL source into an Apache-2.0-with-LLVM-exception backend without a suitable license grant. Pin all repositories by commit and binaries by SHA-256. Do not count multiple forks of the same code as independent implementations.

## 7. LLVM implementation references (R08–R12, R17, R19)

| ID | Reference | Purpose |
|---|---|---|
| R08 | [Developer Policy](https://llvm.org/docs/DeveloperPolicy.html) | New target admission and maintenance |
| R08-STYLE | [Coding Standards](https://llvm.org/docs/CodingStandards.html) | Code style |
| R09 | [Writing an LLVM Backend](https://llvm.org/docs/WritingAnLLVMBackend.html) | Backend architecture |
| R09-CG | [Target-Independent Code Generator](https://llvm.org/docs/CodeGenerator.html) | Selection, scheduling, MC infrastructure |
| R09-IR | [LLVM Language Reference](https://llvm.org/docs/LangRef.html) | IR semantics and datalayout |
| R09-TG | [TableGen documentation](https://llvm.org/docs/TableGen/index.html) | Instruction, register and scheduling definitions |
| R09-GISEL | [GlobalISel](https://llvm.org/docs/GlobalISel/index.html) | Alternative instruction-selection framework |
| R09-MIR | [MIR Language Reference](https://llvm.org/docs/MIRLangRef.html) | Machine IR test format |
| R09-ATOM | [LLVM Atomic Instructions and Concurrency Guide](https://llvm.org/docs/Atomics.html) | Atomic and memory-ordering lowering |
| R10 | [LLVM Testing Guide](https://llvm.org/docs/TestingGuide.html) | lit and regression methodology |
| R10-CHECK | [FileCheck](https://llvm.org/docs/CommandGuide/FileCheck.html) | Test assertions |
| R10-SUITE | [LLVM test-suite](https://github.com/llvm/llvm-test-suite) | Execution and benchmarking corpus |
| R11 | [Clang Cross Compilation](https://clang.llvm.org/docs/CrossCompilation.html) | Driver and triple conventions |
| R11-INT | [Clang Internals Manual](https://clang.llvm.org/docs/InternalsManual.html) | TargetInfo, attributes, builtins |
| R11-LINK | [LLD documentation](https://lld.llvm.org/) | Native linker integration |
| R11-LSCRIPT | [LLD ELF linker script implementation notes](https://lld.llvm.org/ELF/linker_script.html) | Linker script semantics |
| R11-RT | [compiler-rt](https://compiler-rt.llvm.org/) | Runtime support |
| R12 | [System V ELF gABI](https://gabi.xinuos.com/) | Generic ELF format |
| R12-DWARF | [DWARF standards](https://dwarfstd.org/) | Debug information and unwind standards |
| R12-CXX | [Itanium C++ ABI](https://itanium-cxx-abi.github.io/cxx-abi/abi.html) | Informative C++ ABI baseline; confirm target-specific behavior |
| R17 | [LLVM license](https://github.com/llvm/llvm-project/blob/main/LICENSE.TXT) | Source licensing |
| R19 | [LLVM project](https://github.com/llvm/llvm-project) | Pin implementation baseline |
| R19-MC | [LLVM MC implementation](https://github.com/llvm/llvm-project/tree/main/llvm/lib/MC) | MC layer patterns |
| R19-ELF | [LLD ELF implementation](https://github.com/llvm/llvm-project/tree/main/lld/ELF) | ELF linker target patterns |
| R19-RV | [RISC-V target](https://github.com/llvm/llvm-project/tree/main/llvm/lib/Target/RISCV) | Feature gating and mixed instruction widths |
| R19-PPC | [PowerPC target](https://github.com/llvm/llvm-project/tree/main/llvm/lib/Target/PowerPC) | CPU aliases, subtarget features, calling conventions |
| R19-MSP | [MSP430 target](https://github.com/llvm/llvm-project/tree/main/llvm/lib/Target/MSP430) | Small bare-metal target architecture |

## 8. Documentation gaps and baseline acceptance

Before SRS gate G0 closes:

1. Acquire the complete TC1.6.2 Volume 2 PDF, verify its cover and file integrity, and pin both volumes by revision and SHA-256. The publisher lists it and indexed pages identify V1.2.2 (2020-01-15), but full direct retrieval was unsuccessful during this research.
2. Replace the SRS R03 primary ABI citation with EABI v2.9. Retain v2.3 as a historical reference. Audit all existing requirement text and ABI acceptance tests against the newer document; do not assume unchanged behavior.
3. Request current DSP optimization guides, compiler-writer documentation, any newer EABI supplements and compiler-relevant errata through myICP. The 2003 compiler-writer guide is useful but not sufficient for current scheduling latencies.
4. Establish exact device, core, optional extension and stepping registry. Resolve gaps for special/extended derivatives, and do not silently infer ISA support from family names.
5. Acquire applicable device errata and, if approved, ReqIF versions. Record each compiler-relevant erratum and workaround as a traceable requirement or exclusion.
6. Audit each intended ABI against current GCC artifacts, including section flags, ELF relocations, calling conventions, aggregate layout, floating-point, varargs, unwind and C++ behavior. Obtain newer vendor documentation if conflicts remain.
7. Verify the board revisions, chip markings, startup fixtures, flash/debug tooling and runtime dependencies before HIL acceptance.
8. Obtain restricted safety manuals, FMEDA and tool-confidence information only as required for a separately scoped functional safety activity. Do not redistribute restricted or copyrighted documents without permission.

## 9. Reference manifest schema

For every downloaded artifact, maintain a machine-readable manifest containing:

```yaml
id: R01
title: TriCore TC1.6.2 Core Architecture Manual Volume 1
publisher: Infineon Technologies AG
revision: V1.2.2
publication_date: 2020-01-15
source_url: https://www.infineon.com/assets/row/public/documents/10/44/infineon-aurix-architecture-vol1-usermanual-en.pdf
local_path: references/isa/TC162_Vol1.pdf
sha256: null  # populate after verified download
access_class: public
role: normative
applicability: TC1.6.2
review_status: pending
```

Store references outside the public source tree unless redistribution is explicitly permitted. Link each requirement to a reference ID plus printed section/page and, for instructions, mnemonic and encoding form. Record errata by vendor identifier and silicon stepping; record tests by stable test ID and repository commit. A URL alone is not sufficient traceability evidence.

## 10. Suggested request to Infineon

Contact AURIX@infineon.com or use the promoted-user procedure on the [official errata index](https://documentation.infineon.com/aurixtc3xx/docs/riq1721378088453). Ask for the latest available TC1.6.2P ISA and implementation documentation, EABI revisions/supplements, Compiler Writer's Guide, both updated DSP optimization guides, scheduling/latency specifications, applicable device errata and ReqIF archives, debug architecture documentation where required, and the device-specific documentation for every planned TC3xx alias. Ask whether a public redistributable reference or permission for derived machine-readable instruction tables exists. NDA-only information must not be incorporated into publicly distributed code or documentation without authorization.
