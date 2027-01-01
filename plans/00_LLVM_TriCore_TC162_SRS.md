# Software Requirements Specification
## LLVM TriCore EABI Target: AURIX TC3xx / TC1.6.2

| Document control | Value |
|---|---|
| Identifier | SRS-LLVM-TRICORE-TC162 |
| Revision | 0.1.0 |
| Date | 2027-01-01 |
| Status | Proposed requirements baseline; not implemented or qualified |
| Scope | LLVM, Clang, integrated assembler, object utilities, LLD, compiler-rt and bare-metal validation |
| Initial hardware | Infineon TC334 Lite and TC375 Lite |
| Organization | Adapted from MIL-STD-498 Software Requirements Specification (SRS) structure |
| Distribution | Standalone Markdown; proposed for an Apache-2.0 WITH LLVM-exception project |

## Contents

1. [Scope](#1-scope)
2. [Referenced documents](#2-referenced-documents)
3. [Requirements](#3-requirements)
4. [Qualification provisions](#4-qualification-provisions)
5. [Requirements traceability](#5-requirements-traceability)
6. [Notes and release governance](#6-notes-and-release-governance)

# 1. Scope

## 1.1 Identification

The software item is an open-source, 32-bit little-endian TriCore target for LLVM, initially limited to the TC1.6.2 instruction-set architecture (ISA) and the TC1.6.2P application CPU implementation found in the AURIX TC3xx family. It shall provide a reproducible, native Linux-hosted toolchain with bare-metal ELF/EABI interoperability. The target is independent of LLVM's PowerPC target. The proposed repository name is `llvm-tricore-eabi`; the public target name is `tricore`.

## 1.2 System overview

The toolchain converts C, C++, assembly and LLVM IR into executable TriCore ELF images. It supports freestanding firmware and interoperability with existing EABI object code. It does not implicitly configure a board, clock tree, memory map, core startup, CSA pool, watchdog, pin mux or peripherals. Device startup and linker scripts reside in separately versioned board-support fixtures, not in the generic backend.

```mermaid
flowchart TD
    A[C / C++ / LLVM IR / assembly] --> B[Clang / opt / llc]
    B --> C[TriCore instruction selection and register allocation]
    C --> D[LLVM MC / integrated assembler]
    D --> E[ELF32 relocatable objects]
    F[External EABI objects and runtime libraries] --> G[LLD ELF]
    E --> G
    H[Explicit device linker script and startup] --> G
    G --> I[TriCore ELF firmware]
    I --> J[TC334 hardware]
    I --> K[TC375 hardware]
    I --> L[Optional independent ISA emulator]
    E --> M[LLVM object inspection tools]
    I --> M
```

## 1.3 Document overview and normative language

- **Shall** denotes a mandatory requirement at its assigned release gate; **should** denotes a recommendation; **may** denotes permission.
- Every row in section 3 defines one uniquely identified software requirement and its corresponding acceptance factor. IDs are stable and never reused. `AF-` followed by the requirement ID (for example `AF-TC-SEL-001`) is the acceptance-factor identifier.
- Gate **G0** = baseline/provenance; **G1** = MC and ELF object support; **G2** = C/IR/EABI backend; **G3** = native linking and runtime integration; **G4** = complete ISA, optimization, C++ and device validation; **G5** = upstream submission readiness. Requirements remain mandatory at later gates.
- Verification codes: **T** = automated test; **A** = analysis; **I** = inspection; **D** = hardware demonstration. A combination requires all listed methods.
- Acceptance factors specify conditions for passing, not claims that those conditions are currently met. A requirement with an unresolved reference or test oracle is blocked, not passed.
- `Reference` identifies the source or engineering decision. Exact section/page, revision and hash for each applicable ISA encoding and device erratum shall be filled in the implementation trace ledger before acceptance. No guessed section identifiers or instruction counts are normative.

## 1.4 In scope and boundaries

In scope: complete documented TC1.6.2P instruction encoding/decoding, target selection, EABI, C and freestanding C++, code generation, DSP/FPU, privileged instruction access through assembly or specified intrinsics, ELF relocations, native static LLD linking, compiler-rt builtins, debug information, LTO, diagnostics, correctness validation and maintainability.

Out of scope for the baseline: TC1.3/1.6/1.6.1 and TC1.8 as selectable targets, non-TriCore coprocessors (including security, GTM and other independently programmable engines), Linux user space, dynamic loaders/shared libraries, an entire libc/C++ standard library implementation, debugger implementation, device programming utilities, safety certification, exact cycle simulation, and automatic creation of production device startup code. Extensions may be added through separate approved requirements. Instructions inherited from earlier ISAs and still legal on TC1.6.2P remain in scope.

# 2. Referenced documents

The reference IDs below are stable. A reference is not a license grant. The authoritative sources control over compiler behavior observed experimentally; unresolved disagreements shall be recorded and resolved rather than silently copied.

| ID | Document / source | Status and role |
|---|---|---|
| R01 | [Infineon TriCore TC1.6.2 Core Architecture Manual, Volume 1](https://www.infineon.com/assets/row/public/documents/10/44/infineon-aurix-architecture-vol1-usermanual-en.pdf), V1.2.2, 2020-01-15 | Primary architecture reference, cover verified |
| R02 | [Infineon TC3xx manuals index, Architecture Volume 2](https://documentation.infineon.com/aurixtc3xx/docs/qmd1702366622648) | Primary ISA reference; index verified, direct PDF not retrievable during this drafting session; acquisition and revision confirmation are G0 blockers |
| R03 | [TriCore Embedded Applications Binary Interface (EABI), v2.3, February 2007](https://www.audentia-gestion.fr/Infineon/PDF/TriCore_EABI_v2_3.pdf) | Historical primary ABI specification, third-party mirror; confirm newer extensions and provenance |
| R04 | [TC3xx CPU subsystem](https://documentation.infineon.com/aurixtc3xx/docs/dex1702559585636) | TC1.6.2P implementation details |
| R05 | [TC3xx device manual and appendices index](https://documentation.infineon.com/aurixtc3xx/docs/qmd1702366622648) | Device-specific configuration and memory maps |
| R06 | [TC3xx datasheets](https://documentation.infineon.com/aurixtc3xx/docs/nho1702366509393) and [product portfolio](https://www.infineon.com/products/microcontroller/32-bit-tricore/aurix-tc3xx) | Device inventory and CPU identification |
| R07 | [TC3xx device errata](https://documentation.infineon.com/aurixtc3xx/docs/riq1721378088453) | Public errata; some further material may require access approval |
| R08 | [LLVM Developer Policy](https://llvm.org/docs/DeveloperPolicy.html), [Coding Standards](https://llvm.org/docs/CodingStandards.html) | Upstream expectations; pin revisions at G0 |
| R09 | [Writing an LLVM Backend](https://llvm.org/docs/WritingAnLLVMBackend.html), [LLVM Language Reference](https://llvm.org/docs/LangRef.html), [Code Generator](https://llvm.org/docs/CodeGenerator.html) | LLVM architecture and IR contracts |
| R10 | [LLVM Testing Guide](https://llvm.org/docs/TestingGuide.html), [LLVM test-suite](https://github.com/llvm/llvm-test-suite) | Regression infrastructure |
| R11 | [Clang cross-compilation documentation](https://github.com/llvm/llvm-project/blob/main/clang/docs/CrossCompilation.md) | Driver convention reference |
| R12 | [System V ELF specification](https://gabi.xinuos.com/), [DWARF standards](https://dwarfstd.org/) | Generic binary and debug formats; TriCore-specific portions governed by R03 and approved extensions |
| R13 | [NoMore201 TriCore GCC toolchain](https://github.com/NoMore201/tricore-gcc-toolchain) | External GNU compiler, assembler, linker and debugger oracle; pin binary and sources |
| R14 | [tricore-oss](https://github.com/tricore-oss), [LLVM fork](https://github.com/tricore-oss/llvm-project) | Candidate existing implementation; audit license and functionality before reuse |
| R15 | [QEMU TriCore target](https://github.com/qemu/qemu/tree/master/target/tricore) | Optional independent execution oracle; validate exact ISA coverage first |
| R16 | [Infineon TC334 Lite](https://www.infineon.com/evaluation-board/KIT-A2G-TC334-LITE), [TC375 Lite](https://www.infineon.com/evaluation-board/KIT-A2G-TC375-LITE), [iLLD TC3xx](https://github.com/Infineon/illd_release_tc3x), [AURIX examples](https://github.com/Infineon/AURIX_code_examples) | Hardware and independent startup/peripheral fixtures |
| R17 | [LLVM license](https://github.com/llvm/llvm-project/blob/main/LICENSE.TXT) | Licensing baseline |
| R18 | [ISO 26262-8:2018](https://www.iso.org/standard/68390.html) | Informative tool-confidence context only; no certification claim |
| R19 | [LLVM project source](https://github.com/llvm/llvm-project) | Pinned upstream baseline, analogous targets, LLVM MC, Clang, LLD, compiler-rt |
| R20 | This SRS, approved design decisions and change records | Project-defined requirements, naming and acceptance thresholds |

Additional acquisition targets: Infineon TriCore Compiler Writer's Guide and DSP Optimization Guide, current EABI supplements or toolchain documentation for TC1.6.2, implementation-specific pipeline and compiler workaround documentation. Their availability and permitted redistribution must be assessed. Public ISA documentation does not guarantee access to all scheduling or errata material.

# 3. Requirements

## 3.1 Required states and modes

| ID | Gate | Requirement (shall) | Acceptance factor | Method | Reference |
|---|---|---|---|---|---|
| TC-SYS-001 | G0 | Define the supported target as bare-metal little-endian TriCore TC1.6.2/TC1.6.2P only. | Scope manifest lists ISA, CPU implementation, supported languages, object format and excluded modes. | I | R01,R04,R20 |
| TC-SYS-002 | G0 | Pin the LLVM upstream commit and all oracle/tool dependency versions. | Fresh checkout resolves the same hashes and reports them in a generated manifest. | T,I | R08,R19,R20 |
| TC-SYS-003 | G0 | Audit existing TriCore LLVM implementations before choosing reuse or new development. | Report maps existing functionality against every SRS subsystem and records license provenance and failing/missing tests. | I,A | R14,R17 |
| TC-SYS-004 | G0 | Acquire and record the normative ISA, ABI, device and errata documents. | Document manifest contains title, revision, date, source, retrieval status, checksum and permitted access; missing critical sources block affected gates. | I | R01-R07 |
| TC-SYS-005 | G1 | Support assembly-only, disassembly and relocatable-object generation without a C runtime or hardware. | `llvm-mc` and `llvm-objdump` tests execute on a clean Linux host without device tools. | T | R09,R19 |
| TC-SYS-006 | G2 | Support freestanding C and LLVM IR compilation without a hosted standard library. | Compile and execute freestanding reference programs using explicit startup and an external or native linker. | T,D | R03,R09 |
| TC-SYS-007 | G3 | Support complete offline static build and linking. | Build the reference firmware after disconnecting network access with dependencies provisioned. | T | R19,R20 |
| TC-SYS-008 | G4 | Support freestanding C++ without mandatory hosted dependencies. | Cross-compile and execute the C++ feature suite defined in TC-CXX requirements. | T,D | R03,R19 |

## 3.2 Target naming, configuration and external interfaces

### 3.2.1 Proposed public naming contract

These spellings are requirements for the proposed target, not claims about options accepted by today's upstream LLVM or external GCC. `-march` selects the ISA, `-mcpu` selects an implementation or an unambiguous device alias, and `-mtune` changes scheduling only. The canonical LLVM triple is `tricore-unknown-none-eabi`; abbreviated bare-metal ELF spellings are normalized to that target. LLVM's triple parser, ELF object-format detection and Clang driver shall agree on normalization.

| Input | Meaning | Proposed resolution |
|---|---|---|
| `--target=tricore-unknown-none-eabi` | Canonical triple | TriCore, bare metal, EABI, ELF |
| `--target=tricore-none-eabi`, `--target=tricore-elf`, `--target=tricore-none-elf` | Accepted compatibility spellings | Canonical triple |
| `-march=tc162` | ISA selection | TC1.6.2; TC3xx application-core feature baseline only |
| `-mcpu=tc162p` | Explicit CPU selection | TC1.6.2P; implies TC1.6.2 |
| `-mcpu=tc334` | Exact device alias | TC1.6.2P if confirmed in device registry |
| `-mcpu=tc375` | Exact device alias | TC1.6.2P if confirmed in device registry |
| `-mcpu=tc3xx` | Broad family alias | Reject unless approved registry demonstrates uniform ISA and code-generation features; baseline rejects it |
| `-mtune=tc162p` | Scheduling selection | No ISA, ABI or device capability change |
| `-mabi=eabi` | Default ABI | Approved EABI D/A calling convention profile |
| `-march=tc161` / `-march=tc18` | Unsupported ISA | Hard diagnostic |

Example requested interface (not runnable until implemented):

```sh
clang --target=tricore-unknown-none-eabi -mcpu=tc162p -ffreestanding -O2 -c app.c -o app.o
clang --target=tricore-unknown-none-eabi -march=tc162 -ffreestanding -c app.c -o app.o
clang --target=tricore-unknown-none-eabi -mcpu=tc334 -ffreestanding -c app.c -o app.o
clang --target=tricore-unknown-none-eabi -march=tc162 -mcpu=tc375 -ffreestanding -c app.c -o app.o
llc -mtriple=tricore-unknown-none-eabi -mcpu=tc162p app.ll -o app.s
llvm-mc -triple=tricore-unknown-none-eabi -mcpu=tc162p -filetype=obj app.s -o app.o
llvm-objdump -d --mcpu=tc162p app.o
clang --target=tricore-unknown-none-eabi -mcpu=tc375 -fuse-ld=lld -nostdlib -Wl,-T,tc375.ld startup.o app.o -o app.elf
```

| ID | Gate | Requirement (shall) | Acceptance factor | Method | Reference |
|---|---|---|---|---|---|
| TC-SEL-001 | G1 | Register a distinct `tricore` LLVM triple architecture and ELF object format. | Triple normalization, target lookup and ELF output tests pass for every documented spelling. | T | R11,R19,R20 |
| TC-SEL-002 | G1 | Accept the canonical and abbreviated triples in the naming table. | Each input normalizes identically; malformed or unsupported OS/ABI triples are rejected. | T | R11,R20 |
| TC-SEL-003 | G1 | Require explicit ISA or CPU selection for code generation and assembly, except where a supported ELF input establishes the ISA unambiguously for inspection. | Missing selection causes a nonzero exit and explanatory diagnostic; raw disassembly requires explicit selection; ELF inspection tests distinguish metadata present/absent. | T | R20 |
| TC-SEL-004 | G2 | Implement Clang `-march=tc162` and `-mcpu=tc162p` with a common resolved TC3xx application-core profile. | Driver `-###`, emitted IR attributes, assembly and MC encoding tests agree; no claim of optional MMU support. | T | R01,R04,R11,R20 |
| TC-SEL-005 | G2 | Resolve approved chip aliases to a single explicit ISA and CPU feature profile. | `tc334` and `tc375` resolve to the approved profile; generated objects match the core-only profile for identical errata/tuning settings. | T,I | R04-R06,R20 |
| TC-SEL-006 | G2 | Reject conflicting `-march` and `-mcpu` combinations irrespective of argument order. | Consistent pairs pass; incompatible pairs fail in both orders; no object is produced. | T | R20 |
| TC-SEL-007 | G2 | Keep `-mtune` independent of ISA legality and ABI. | Compared tuned/untuned builds have identical feature and ABI metadata and equivalent execution; invalid tune names fail. | T | R09,R20 |
| TC-SEL-008 | G1 | Use a shared target-parser database for driver, backend and MC CPU/feature lookup. | Enumerated supported names agree across components; adding a registry entry cannot create a driver-only alias. | T,I | R19,R20 |
| TC-SEL-009 | G1 | Reject unsupported CPUs, ISA versions, misspellings and unavailable feature combinations without silent fallback. | Negative tests cover unknown chip, `tc161`, `tc18`, `tc3xx`, contradictory features and unsupported endianness. | T | R20 |
| TC-SEL-010 | G2 | Preserve effective ISA, CPU and feature attributes in LLVM IR and bitcode. | `clang -emit-llvm`, `llvm-dis`, `opt` and `llc` round-trip attributes; conflicts at backend entry fail. | T | R09,R19 |
| TC-SEL-011 | G2 | Validate per-function target attributes against the module ABI and selected device. | Legal tuning changes pass; higher ISA, incompatible ABI and device-incompatible features are rejected. | T | R09,R20 |
| TC-SEL-012 | G2 | Supply target-specific predefined macros for architecture, selected CPU, and approved exact device alias with documented names and values. | `clang -dM -E` snapshots verify the documented macro set and absence of a chip macro for core-only selection. | T | R11,R13,R20 |
| TC-SEL-013 | G2 | Support `-mabi=eabi`; diagnose non-implemented ABI profiles explicitly. | Default and explicit EABI compile identically; unsupported ABI options fail. | T | R03,R20 |
| TC-SEL-014 | G2 | Separate chip selection from physical CPU index and board configuration. | `-mcpu=tc375` does not choose a core number, memory map, startup routine or linker script; driver test confirms no implicit board files. | T | R04,R05,R20 |
| TC-SEL-015 | G2 | Provide target help and discoverable supported CPUs, features and aliases. | CLI help matches the registry; help works without supplying a CPU and exits successfully. | T | R19,R20 |
| TC-SEL-016 | G2 | Normalize approved GCC-compatible legacy options only where semantics are identical and documented. | For any supported compatibility option (candidate `-mtc162`), equivalence tests pass; unapproved options are rejected. | T | R13,R20 |
| TC-SEL-017 | G2 | Apply an explicit silicon stepping/errata policy independent of the CPU ISA. | Approved stepping option or configuration selects a versioned errata profile; unknown stepping is rejected when a stepping-specific guarantee is requested. | T,I | R07,R20 |
| TC-SEL-018 | G4 | Enforce consistent target and ABI metadata in LTO and ThinLTO. | Compatible modules link and execute; incompatible target features or ABIs produce actionable diagnostics before final code emission. | T | R09,R19 |

### 3.2.2 Device support inventory

The following is a coverage obligation by family, not an assertion that all part-number combinations exist. The exact commercial-device list must be derived from datasheets and approved silicon records. Family names and wildcard strings are documentation identifiers, not automatically accepted `-mcpu` inputs. Full ordering codes and package suffixes are not implicitly stripped.

| Family / variant | Candidate examples or coverage | Device validation |
|---|---|---|
| TC32x / TC32xLP | All documented TC1.6.2P application-core variants | Registry + datasheet + errata review |
| TC33x | TC334 first; remaining documented variants | TC334 physical execution; remaining registry verification |
| TC33xEXT | Documented extended variants | Registry + errata review |
| TC35x / TC35xTA | Documented variants | Registry + errata review |
| TC36x / TC36xDP | Documented variants | Registry + errata review |
| TC37x | TC375 first; remaining documented variants | TC375 physical execution; remaining registry verification |
| TC37xEXT | Documented extended variants | Registry + errata review |
| TC38x / TC38xQP | Documented variants | Registry + errata review |
| TC39x / TC39xXA | Documented variants | Registry + errata review |
| TC3Ex or other TC3-prefixed parts | Discovery candidates, not preapproved aliases | Admit only after source-backed ISA confirmation |

| ID | Gate | Requirement (shall) | Acceptance factor | Method | Reference |
|---|---|---|---|---|---|
| TC-DEV-001 | G0 | Produce an authoritative TC3xx device registry from manufacturer sources. | Every family above has a disposition and document reference; all discovered exact devices are listed or excluded with reason. | I | R04-R07 |
| TC-DEV-002 | G2 | Represent each supported alias with exact device name, ISA, CPU profile, feature set, source, supported stepping policy and evidence status. | Schema validation and uniqueness tests pass; required fields are nonempty; unverified entries are not exposed. | T,I | R04-R07,R20 |
| TC-DEV-003 | G2 | Enable TC334 and TC375 aliases only after validating their application CPU and compiler-relevant features. | Datasheet/appendix review and alias normalization tests pass for both. | T,I | R04-R06 |
| TC-DEV-004 | G4 | Implement every confirmed unambiguous TC3xx exact-device alias in the approved registry. | All approved aliases resolve; a generated coverage report contains zero unimplemented approved entries. | T,I | R05-R07 |
| TC-DEV-005 | G4 | Distinguish compile-verified, emulator-verified and hardware-verified device status. | Support matrix makes no physical-validation claim for a device lacking board evidence. | I | R20 |
| TC-DEV-006 | G4 | Treat checker/lockstep cores as safety mechanisms rather than independently schedulable application CPUs unless explicitly documented otherwise. | Documentation and startup examples never enumerate a checker as an independently programmed core. | I,D | R04,R05 |
| TC-DEV-007 | G4 | Keep board, startup, memory-map and peripheral data outside generic instruction selection. | Core-only programs compile without board metadata; device BSP fixtures contain explicit memory regions and startup ownership. | I,T | R04,R05,R16 |

## 3.3 Architectural model and instruction inventory

| ID | Gate | Requirement (shall) | Acceptance factor | Method | Reference |
|---|---|---|---|---|---|
| TC-ISA-001 | G1 | Implement 32-bit addresses, little-endian byte order and both legal instruction lengths. | MC byte vectors, pointer layout tests and mixed-width instruction streams match approved architecture expectations. | T | R01,R02 |
| TC-ISA-002 | G1 | Model all architectural data and address registers and legal paired/subregister forms. | Register enumeration, alias overlap and invalid-pair tests cover every documented register form. | T | R01,R02,R03 §2.1 |
| TC-ISA-003 | G1 | Model implicit operands and side effects including status, carry, saturation and context-control state wherever applicable. | Every inventory form has reviewed read/write/implicit-def metadata; MIR and optimizer tests protect dependent uses. | T,I | R01,R02 |
| TC-ISA-004 | G0 | Create a machine-readable TC1.6.2 instruction inventory with one entry per distinct encoding/operand form. | Independent review reconciles inventory to all manual instruction and encoding tables; discrepancies are closed or blocked. | I,A | R02 |
| TC-ISA-005 | G1 | Record form ID, mnemonic, length, bit mask/value, fields, signedness, scaling, constraints, features, side effects, reference and verification status. | Schema checks every inventory entry; no missing mandatory field or duplicate ID. | T | R01,R02,R20 |
| TC-ISA-006 | G1 | Derive or cross-check TableGen encoding/decoding definitions against the inventory. | CI rejects unexplained differences or ambiguous encodings; manual overrides carry rationale and tests. | T | R02,R09 |
| TC-ISA-007 | G4 | Implement every documented encoding legal for the TC1.6.2P profile, including privileged/system and DSP instructions. | Inventory report shows 100% legal-form assembler and disassembler coverage, with no unresolved mandatory forms. | T,I | R01,R02,R04 |
| TC-ISA-008 | G4 | Inventory optional architectural extensions not present on the selected implementation and gate them correctly. | Unsupported forms are rejected in assembly and not emitted by codegen; disassembler identifies unavailable encodings according to documented policy. | T | R01,R02,R04 |
| TC-ISA-009 | G1 | Detect encoding overlaps, reserved values, width ambiguity and invalid operand combinations. | Mask-intersection analysis passes or documents intentional aliases with deterministic decode rules. | A,T | R02 |
| TC-ISA-010 | G4 | Define a semantics coverage disposition per form: generic codegen, target intrinsic, inline/standalone assembly only, or unavailable. | Every inventory row has a justified disposition; all mandatory codegen/intrinsic mappings have passing tests. | T,I | R02,R09,R20 |
| TC-ISA-011 | G4 | Generate instruction and feature documentation from the same approved inventory or verify it against that inventory. | Published supported-form list matches tested coverage and makes no unsupported completeness claim. | T,I | R02,R20 |

## 3.4 Machine code layer, assembler and disassembler

| ID | Gate | Requirement (shall) | Acceptance factor | Method | Reference |
|---|---|---|---|---|---|
| TC-MC-001 | G1 | Register MC target info, assembler parser, emitter, printer, disassembler, asm backend and ELF streamer. | LLVM tools locate all components with `tricore` target enabled. | T | R09,R19 |
| TC-MC-002 | G1 | Parse documented register names, immediates, symbols, addressing expressions and aliases according to an approved GNU-compatible syntax profile. | Positive tests cover the syntax grammar; negative tests reject malformed or ambiguous operands with source locations. | T | R02,R13 |
| TC-MC-003 | G1 | Encode 16-bit and 32-bit forms exactly as defined by the ISA. | For each enabled form, independent expected-byte test and round-trip test pass; no self-generated-only oracle. | T | R02 |
| TC-MC-004 | G1 | Enforce register classes, legal pairs, immediate widths, sign, scaling and alignment constraints. | Every operand constraint has legal edge cases and one invalid case for each boundary direction where applicable. | T | R02 |
| TC-MC-005 | G1 | Emit deterministic canonical assembly for legal instructions and document equivalent aliases. | `asm -> bytes -> disasm -> bytes` preserves legal encodings in explicit-width mode; intentional aliases have canonicalization tests. | T | R02,R13 |
| TC-MC-006 | G1 | Decode mixed-width instructions at correct boundaries and handle truncated/reserved encodings safely. | Odd addresses, truncated buffers and reserved patterns cause bounded failure or documented raw-byte output; no crash or overread. | T | R02,R19 |
| TC-MC-007 | G1 | Support common ELF assembler directives, symbols, sections, alignment, data, visibility and CFI directives applicable to the profile. | Assemble and inspect representative startup and CFI files; unsupported target directives fail explicitly. | T | R03 §4,R12 |
| TC-MC-008 | G1 | Provide deterministic explicit-width syntax or an equivalent mechanism for forms with multiple lengths. | Exact-form assembly/disassembly round-trip tests pass for every multi-length alias pair. | T | R02,R13 |
| TC-MC-009 | G1 | Resolve local fixups and retain unresolved symbolic fixups as correct relocation records. | Forward/backward, local/external, section-relative and addend tests match expected object bytes and records. | T | R03 §4.4 |
| TC-MC-010 | G1 | Diagnose out-of-range fixups that cannot be legally relaxed. | Boundary and one-past-range tests produce correct bytes or a nonzero diagnostic, never truncation. | T | R02,R03 §4.4 |
| TC-MC-011 | G4 | Implement legal assembler branch relaxation where required by the supported syntax profile. | Near/far layouts converge to legal code or fail deterministically; no unintended changes to flags or semantics. | T | R02,R03 |
| TC-MC-012 | G4 | Provide GNU assembler source compatibility for the documented subset needed by the reference startup and runtime sources. | Both assemblers build the pinned fixtures; semantic differences are enumerated and unsupported syntax is diagnosed. | T | R13,R16 |
| TC-MC-013 | G4 | Fuzz parser and decoder using deterministic regression seeds and sanitizers. | Minimum 100,000 generated inputs per parser/decoder campaign; zero sanitizer failures, crashes or hangs; discovered failures become tests. | T | R10,R20 |

## 3.5 LLVM IR, Clang frontend and data layout

| ID | Gate | Requirement (shall) | Acceptance factor | Method | Reference |
|---|---|---|---|---|---|
| TC-IR-001 | G2 | Implement one authoritative TriCore EABI data layout shared by Clang and LLVM backend. | Exact layout string, endianness, pointer and scalar alignments agree; mismatched explicit layout is diagnosed where unsupported. | T | R03 §2.1,R09 |
| TC-IR-002 | G2 | Implement all fundamental C type widths, signedness, alignments and floating formats for the approved ABI. | `sizeof`, `_Alignof`, `CHAR_BIT`, predefined macros and limits tests match the approved ABI matrix and independent GCC probes. | T | R03 §2.1 |
| TC-IR-003 | G2 | Implement layout of arrays, structures, unions, bit-fields, packed and explicitly aligned objects. | Cross-compiler layout and byte-image fixtures cover mixed types, nesting, zero-width fields and alignment boundaries. | T | R03 §2.1.4-2.1.5 |
| TC-IR-004 | G2 | Define integer promotion, enum representation, pointer conversion and `size_t`/`ptrdiff_t` consistent with the ABI. | C static assertions and cross-compiler interface fixtures pass. | T | R03 §2.1,R09 |
| TC-IR-005 | G2 | Set appropriate native/legal integer types and legalize unsupported widths without changing LLVM IR semantics. | IR tests cover i1/i8/i16/i32/i64/i128, unusual widths, conversions and split arithmetic. | T | R09 |
| TC-IR-006 | G2 | Preserve volatile operations and documented alignment in MMIO code. | IR and disassembly tests show required access width, count and ordering; target hardware loopback confirms representative register accesses. | T,D | R01,R09,R16 |
| TC-IR-007 | G2 | Reject unsupported address spaces or implement them with documented semantics. | Invalid address spaces produce diagnostics; all enabled address-space cast/load/store combinations pass. | T | R09,R20 |
| TC-IR-008 | G2 | Support Clang GNU extended inline assembly constraints, operand modifiers and clobbers for documented TriCore register classes. | Tests cover data/address registers, legal immediates, tied and early-clobber operands, memory and condition/status effects, and invalid constraints. | T | R02,R13,R19 |
| TC-IR-009 | G2 | Implement `-ffreestanding`, target predefined macros and explicit sysroot handling without host header/library contamination. | Driver and include-search tests run with empty sysroot and verify no accidental host ABI inputs. | T | R11,R19 |
| TC-IR-010 | G4 | Preserve LLVM IR poison/undef, overflow flags, aliasing and memory ordering semantics during target lowering. | Target-specific transformation tests and defined-behavior differential programs pass across optimization levels. | T | R09,R10 |

## 3.6 Calling convention, EABI and CSA management

Normative ABI baseline: EABI v2.3 standard D/A register model, extended only by separately approved TC1.6.2 compatibility records. The EABI also defines alternate conventions; their existence does not mean the initial compiler may silently mix them. A claim of complete EABI conformance is prohibited until the exact optional/mandatory profiles and modern extensions are resolved.

| ID | Gate | Requirement (shall) | Acceptance factor | Method | Reference |
|---|---|---|---|---|---|
| TC-ABI-001 | G0 | Publish a versioned ABI contract for type layout, calling model, register reservations, stack, ELF flags and relocations. | Contract cites exact R03 clauses and approved TC1.6.2 supplements; disagreements with GNU have explicit disposition. | I,A | R03,R13 |
| TC-ABI-002 | G2 | Implement register roles, reserved/global registers, stack pointer and return-address handling. | Assembly/IR fixtures verify register allocation excludes reserved registers and conforms to ABI across calls. | T | R03 §2.1.1,§2.2.1 |
| TC-ABI-003 | G2 | Implement argument assignment to data/address registers and stack including exhausted register banks. | Mixed pointers, narrow/wide integers, floats and stack overflow arguments execute in both LLVM-to-GCC and GCC-to-LLVM directions. | T,D | R03 §2.2.3 |
| TC-ABI-004 | G2 | Implement scalar, pointer, wide, aggregate and indirect return conventions. | Bidirectional caller/callee matrix verifies return bytes, registers and hidden parameters for all classified types. | T,D | R03 §2.2.5 |
| TC-ABI-005 | G2 | Implement pass-by-value aggregates and ABI classification of small and large composite values. | Fixtures include every size/alignment transition and nested aggregate cases in both compiler directions. | T | R03 §2.2.3 |
| TC-ABI-006 | G2 | Implement variadic functions, default promotions and `va_list` operations according to the selected ABI. | LLVM and GNU variadic callers/callees exchange mixed types, register/stack boundaries and `va_copy` successfully. | T,D | R03 §2.2.4 |
| TC-ABI-007 | G2 | Implement stack alignment, stack slots, outgoing call areas, spill alignment and frame-pointer policy. | Stack canaries and alignment probes pass at entry, nested calls, dynamic allocations and high register pressure. | T,D | R03 §2.2.2 |
| TC-ABI-008 | G2 | Implement direct/indirect calls and returns with correct hardware context-save semantics. | Recursive and indirect call tests preserve registers, return addresses and CSA linkage; post-call state matches expected state. | T,D | R01,R03 §2.2 |
| TC-ABI-009 | G2 | Model call-preserved/clobbered registers and overlapping pairs consistent with both ABI and CSA behavior. | MIR register-mask tests and register-sentinel hardware tests pass across all call forms. | T,D | R01,R03 §2.2 |
| TC-ABI-010 | G2 | Keep CSA initialization external to ordinary functions and document valid startup assumptions. | Reference startup initializes context resources before first normal call; freestanding functions emit no hidden CSA initialization. | I,D | R01,R04 |
| TC-ABI-011 | G2 | Support recursive calls and frame address handling without corrupting hardware contexts. | Recursion depth sweep below configured limit returns normally; supported builtins work and unsupported depths diagnose or follow documented limitations. | T,D | R01,R03,R09 |
| TC-ABI-012 | G4 | Implement interrupt/trap function entry and exit conventions with explicit supported attributes and restrictions. | Handler tests verify the appropriate context preservation and return mechanism; invalid signatures/attributes fail; normal functions cannot accidentally emit interrupt returns. | T,D | R01,R04 |
| TC-ABI-013 | G4 | Validate lower-context save/restore, nested interrupts and context balance where required by the supported handler convention. | Controlled interrupt nesting and sentinel register tests verify no context leak or corruption. | T,D | R01,R04 |
| TC-ABI-014 | G4 | Implement or explicitly reject alternate stack-model and mixed-model calling conventions. | Unsupported forms are diagnosed; if supported, independent ABI fixtures cover model transitions and markers. | T,I | R03 §2.3-2.4 |
| TC-ABI-015 | G4 | Perform tail-call optimization only when ABI and CSA invariants are preserved. | Positive and negative `tail`/`musttail` tests verify correct context depth and results; unimplementable `musttail` fails. | T,D | R01,R09 |
| TC-ABI-016 | G4 | Implement supported naked-function semantics with restrictions on statements that require an ordinary frame. | Valid assembly-only fixtures emit no generated prologue/epilogue; invalid constructs diagnose. | T | R01,R19 |
| TC-ABI-017 | G4 | Define unwind, frame walking and nonlocal-control-transfer support boundaries accounting for CSA. | Documented supported cases pass debugger/unwind tests; unsupported exceptions or builtins fail or are explicitly excluded by the language profile. | T,I | R01,R03 §4.5 |
| TC-ABI-018 | G4 | Implement supported EABI memory models and small-data/address-register conventions without reserving undocumented registers. | Approved models pass section, relocation and cross-compiler tests; unimplemented models produce diagnostics. | T | R03 §2.5 |
| TC-ABI-019 | G4 | Ensure stable ABI across all optimization levels and compatible CPU/device aliases. | Cross-compiler and cross-optimization caller/callee matrix passes without ABI-specific differences. | T,D | R03,R20 |

## 3.7 Code generation, arithmetic and register allocation

| ID | Gate | Requirement (shall) | Acceptance factor | Method | Reference |
|---|---|---|---|---|---|
| TC-CG-001 | G2 | Implement a functional LLVM target machine, subtarget, register info, instruction info, lowering and assembly printer. | `llc` compiles the target smoke suite with machine verifier enabled. | T | R09,R19 |
| TC-CG-002 | G2 | Provide at least one complete production instruction-selection path; SelectionDAG is an acceptable initial choice. | All baseline IR lowering tests pass without unsupported generic legalization or fallback to another architecture. | T | R09,R20 |
| TC-CG-003 | G2 | Lower integer add/subtract, multiply, division, remainder, comparisons, logic and shifts for supported widths. | Directed boundary tests and deterministic differential execution match a defined-behavior reference. | T | R02,R09 |
| TC-CG-004 | G2 | Lower sign/zero extension, truncation, bit manipulation and carry/borrow chains. | IR and execution tests cover carry propagation, sign extremes and cross-word operations. | T | R02,R09 |
| TC-CG-005 | G2 | Lower aligned and unaligned memory operations according to hardware legality and IR alignment. | All supported widths and alignments pass; no illegal unaligned access is generated. | T,D | R01,R02,R09 |
| TC-CG-006 | G2 | Lower pointer arithmetic, global addresses, constants, frame indices and relocatable address construction. | Boundary constants and addresses, including high/low carry cases, link and execute correctly. | T | R02,R03 §4.4 |
| TC-CG-007 | G2 | Lower control flow, select, phi, switches, jump tables and indirect branches. | Conditional edge tests, dense/sparse switches and indirect control-flow fixtures pass. | T | R02,R09 |
| TC-CG-008 | G2 | Implement register allocation for separate address/data classes and legal pairs. | Register-pressure MIR tests verify copy insertion, coalescing, spills, reloads and no illegal class assignment. | T | R01,R02,R09 |
| TC-CG-009 | G2 | Expand all target pseudos before MC emission. | Machine verifier and object emission tests find zero unresolved pseudos; each pseudo has expansion tests. | T | R09,R19 |
| TC-CG-010 | G2 | Support large stack frames, dynamic stack allocation and offsets outside single-instruction range. | Frame-size sweep, alloca and stack-canary tests pass without immediate truncation. | T,D | R02,R03 |
| TC-CG-011 | G2 | Implement correct constant materialization for all legal scalar bit patterns. | Boundary vectors plus at least 10,000 deterministic random 32-bit constants reproduce exact bits. | T | R02 |
| TC-CG-012 | G2 | Lower memory intrinsics with correct overlap, alignment and volatility semantics. | `memcpy`, `memmove`, `memset` tests cover zero length, overlap where legal, alignment and runtime-call variants. | T | R09 |
| TC-CG-013 | G4 | Implement branch reach handling for long functions and distant symbols. | Constructed range-boundary programs link/execute correctly or issue an explicit error where no legal expansion exists. | T | R02,R03 |
| TC-CG-014 | G4 | Select legal 16-bit encodings when profitable, without altering side effects or violating register/immediate restrictions. | Size-mode tests and encoding equivalence fixtures pass; optimization corpus reports 16/32-bit mix. | T | R02,R09 |
| TC-CG-015 | G4 | Use hardware loop instructions only when iteration, branch, register and architectural constraints are satisfied. | Zero/one/many iteration and nested loop tests pass; ineligible loops retain legal ordinary control flow. | T | R02 |
| TC-CG-016 | G4 | Provide correct code for `-O0`, `-O1`, `-O2`, `-O3`, `-Os` and `-Oz`. | All applicable functional corpus tests pass at each level; no correctness failure is waived as an optimization issue. | T | R09,R10 |
| TC-CG-017 | G4 | Preserve architectural special-register and status dependencies through optimization and scheduling. | MIR/assembly regression tests cover hazards, flags, system operations and inline asm clobber interactions. | T | R01,R02 |
| TC-CG-018 | G4 | Support a documented set of LLVM instrumentation features and explicitly identify unavailable features. | Supported instrumented programs compile/run; unsupported target instrumentation fails before miscompilation. | T,I | R19,R20 |

## 3.8 Floating point, DSP, atomic operations and system instructions

| ID | Gate | Requirement (shall) | Acceptance factor | Method | Reference |
|---|---|---|---|---|---|
| TC-EXT-001 | G2 | Implement floating-point type representation and ABI independently of hardware instruction selection. | Float/double layout and cross-compiler argument/return tests pass; changing implementation strategy does not silently change ABI. | T | R01,R03 |
| TC-EXT-002 | G4 | Lower supported single-precision floating operations to legal hardware instructions or semantically equivalent runtime calls. | Arithmetic, comparison, conversion, signed zero, NaN, infinity and subnormal cases pass against the documented execution profile. | T,D | R01,R02,R04 |
| TC-EXT-003 | G4 | Lower unsupported floating operations, including double-precision arithmetic without native support, to correct software implementations. | No unsupported opcode emitted; reference arithmetic vectors and runtime interoperability tests pass. | T,D | R01,R02,R04 |
| TC-EXT-004 | G4 | Respect floating-point rounding, exception and contraction requirements of the supported language/IR mode. | Strict and fast-math tests distinguish permitted transformations; unimplemented strict operations diagnose instead of silently using relaxed semantics. | T | R01,R02,R09 |
| TC-EXT-005 | G4 | Implement a documented FPU policy and feature gating without introducing an undocumented hard/soft-float ABI distinction. | Driver, IR and object tests confirm policy; unsupported policy combinations fail. | T,I | R01,R03,R04 |
| TC-EXT-006 | G4 | Expose legal packed arithmetic, multiply-accumulate, saturation, bit-field and DSP operations through documented LLVM intrinsics or generic lowering. | Each approved operation has semantic, encoding and codegen tests including signedness and saturation limits. | T,D | R02,R09 |
| TC-EXT-007 | G4 | Implement target intrinsics with precise argument types, immediate constraints, memory effects and side effects. | Verifier rejects invalid signatures/operands; optimization tests preserve side effects and fold only legal pure operations. | T | R02,R09 |
| TC-EXT-008 | G4 | Provide documented Clang builtins for approved target intrinsics and system operations. | Every supported builtin has frontend signature, invalid-operand and IR lowering tests. | T | R02,R19 |
| TC-EXT-009 | G4 | Support all valid privileged and special-register instructions in assembler, independent of whether ordinary C can call them. | Instruction inventory coverage includes each applicable system form; compiler does not introduce privileged instructions into ordinary code without an explicit semantic request. | T,I | R01,R02 |
| TC-EXT-010 | G4 | Lower LLVM atomic operations and C/C++ atomics according to a documented TC1.6.2P memory model mapping. | Tests cover load/store, exchange, compare-exchange, RMW, fences, orderings and supported widths; unsupported widths use verified runtime calls or diagnose. | T,D | R01,R02,R09 |
| TC-EXT-011 | G4 | Use synchronization instructions and compiler barriers where required by the mapping, distinguishing memory ordering from device cache maintenance. | Litmus tests and disassembly review cover acquire, release, sequentially consistent and relaxed cases; mapping is reviewed independently. | T,A,D | R01,R04,R09 |
| TC-EXT-012 | G4 | Report lock-free atomic widths consistently with the implemented lowering and runtime. | `__atomic_always_lock_free`, macros and IR/assembly agree; cross-core hardware stress tests pass for claimed lock-free widths. | T,D | R01,R09 |
| TC-EXT-013 | G4 | Specify behavior for volatile device access, synchronization and core special-function register intrinsics without conflating them. | Side-effecting intrinsic tests survive dead-code elimination and scheduling; hardware test confirms defined access behavior. | T,D | R01,R02,R04 |

## 3.9 Scheduling, code size and device errata

| ID | Gate | Requirement (shall) | Acceptance factor | Method | Reference |
|---|---|---|---|---|---|
| TC-OPT-001 | G2 | Supply a correctness-first conservative scheduling policy when verified timing data are unavailable. | Target compiles with no fabricated cycle-accurate scheduling data; documentation identifies missing evidence and correctness restrictions. | I,T | R01,R04,R20 |
| TC-OPT-002 | G4 | Model TC1.6.2P scheduling resources and latencies only where supported by authoritative or measured evidence. | Each modeled resource has provenance and benchmark evidence; unsupported values are marked conservative, not presented as exact. | A,D | R04,R20 |
| TC-OPT-003 | G4 | Prevent scheduling and peephole passes from violating documented instruction hazards and dependency rules. | Each identified hazard has positive/negative MIR tests and, where reproducible, board execution evidence. | T,D | R01,R02,R07 |
| TC-OPT-004 | G4 | Establish an errata register by device and silicon stepping covering compiler-relevant defects. | Each erratum is applicable/not applicable/blocked with source, rationale, mitigation and test disposition. | I,A | R07 |
| TC-OPT-005 | G4 | Implement required compiler workarounds for supported stepping profiles. | Every applicable compiler-owned workaround has positive/negative codegen tests and evidence; unresolved mandatory errata block stepping-qualified support. | T,I | R07 |
| TC-OPT-006 | G4 | Distinguish device startup or application mitigations from compiler-owned workarounds. | Errata report assigns ownership and references required external actions; compiler does not claim to fix unrelated hardware defects. | I | R07,R20 |
| TC-OPT-007 | G4 | Publish a deterministic benchmark corpus measuring code size, runtime, stack usage and static instruction mix versus pinned GNU toolchain. | Raw data, build flags, compiler hashes, board configuration and methodology permit independent reproduction. | A,D | R13,R16,R20 |
| TC-OPT-008 | G4 | Prevent silent regression of accepted code-size/performance baselines. | Regression beyond 10% in median code size or median execution cycles on the frozen corpus requires documented review and approval; correctness always takes precedence. | T,A | R20 |
| TC-OPT-009 | G4 | Implement optional small-data, compact encoding, hardware loop and DSP optimizations only under verified legality conditions. | Optimization-specific tests demonstrate correct eligibility and no false activation; comparison report lists enabled passes. | T | R02,R03,R09 |

## 3.10 ELF object format and binary utilities

| ID | Gate | Requirement (shall) | Acceptance factor | Method | Reference |
|---|---|---|---|---|---|
| TC-ELF-001 | G1 | Emit ELF32 little-endian objects with the registered TriCore ELF machine identifier. | GNU readelf and LLVM readobj independently recognize the machine, class, encoding and relocatable object type. | T | R03 §4.1,R12 |
| TC-ELF-002 | G1 | Implement TC1.6.2 ELF flag values and merge semantics using documented extensions, not guessed values from the older EABI. | Approved flag matrix matches authoritative/independently validated objects; unknown flags are diagnosed under the supported compatibility policy. | T,I | R03 §4.1.3,R13 |
| TC-ELF-003 | G1 | Maintain a versioned relocation registry with numeric type, symbolic name, expression, field layout, overflow policy and addend representation. | Registry reconciles EABI and approved modern extensions; zero duplicate numeric IDs or unresolved mandatory semantics. | T,I | R03 §4.4,R12,R13 |
| TC-ELF-004 | G1 | Emit correct relocation records for enabled instruction and data forms. | Independent expected record/byte tests cover each enabled relocation and addend sign, scaling and symbol case. | T | R03 §4.4 |
| TC-ELF-005 | G1 | Implement correct section flags, alignment, section types, symbol binding, visibility and common-symbol behavior. | Object-inspection tests match ABI expectations and cross-tool interpretation. | T | R03 §4.2-4.3,R12 |
| TC-ELF-006 | G1 | Add target-aware relocation and flag printing in LLVM object readers. | `llvm-readobj` and `llvm-readelf` decode all approved values; unknown values display safely without mislabeling. | T | R19 |
| TC-ELF-007 | G1 | Support TriCore disassembly in `llvm-objdump` for raw and ELF input under the target-selection policy. | Tests cover correct and conflicting CPU selection, relocations, section offsets, symbols and mixed instruction lengths. | T | R19,R20 |
| TC-ELF-008 | G3 | Support target object processing by `llvm-ar`, `llvm-ranlib`, `llvm-nm`, `llvm-size`, `llvm-objcopy` and `llvm-strip` where applicable. | Mixed GNU/LLVM archives resolve; strip/objcopy preserve executable bytes, required metadata and correct format. | T | R12,R19 |
| TC-ELF-009 | G3 | Generate raw binary and Intel HEX from supported static firmware images. | Independent byte/address comparison confirms output for multiple load segments, holes and explicit fill policy. | T | R19,R20 |
| TC-ELF-010 | G4 | Reject malformed or unsupported ELF relocation and architecture data safely. | Corrupt object corpus causes deterministic diagnostics rather than crashes or silent acceptance. | T | R12,R20 |

## 3.11 Native LLD linking

| ID | Gate | Requirement (shall) | Acceptance factor | Method | Reference |
|---|---|---|---|---|---|
| TC-LD-001 | G3 | Implement TriCore static ELF linking in LLD with no GNU linker dependency for the native flow. | Clang selects `ld.lld` with `-fuse-ld=lld`; complete reference firmware links with only LLVM tools and approved runtime objects. | T | R19,R20 |
| TC-LD-002 | G3 | Apply every relocation required by the G3 codegen, startup and runtime subset. | Each subset relocation has independent linked-byte tests and external object interoperability tests. | T | R03 §4.4,R13 |
| TC-LD-003 | G4 | Support all approved static-link relocation types applicable to the TC1.6.2P target. | Relocation coverage report is 100% for the frozen static-link registry; excluded dynamic/optional types are explicitly classified. | T,I | R03 §4.4,R13 |
| TC-LD-004 | G3 | Validate relocation range, alignment and representability before patching fields. | At-minimum, at-maximum and one-past-boundary tests pass for each field; impossible relocation fails with symbol and site information. | T | R02,R03 |
| TC-LD-005 | G3 | Implement correct split-address and addend arithmetic, including signed low-part carry/borrow. | Boundary vectors and nonzero addends match the approved relocation equations and independent oracle. | T | R03 §4.4 |
| TC-LD-006 | G3 | Merge ABI and ISA flags only according to the approved compatibility rules. | Compatible mixed LLVM/GNU objects link; incompatible or unknown required architecture/ABI flags fail without generating a usable image. | T | R03,R13 |
| TC-LD-007 | G3 | Support explicit GNU-style linker scripts for memory regions, section placement, alignment, load/run addresses and symbols needed by reference firmware. | TC334 and TC375 scripts link; map and ELF program headers satisfy checked bounds and entry requirements. | T,I | R05,R16,R19 |
| TC-LD-008 | G3 | Support archive extraction, weak/strong resolution, section garbage collection, COMDAT and relocatable linking where applicable. | Mixed toolchain archive and section tests verify resolution, retention and `-r` relocation behavior. | T | R12,R19 |
| TC-LD-009 | G4 | Implement target-specific range extension, veneers or relaxation wherever required for the supported link model. | Near/far stress programs execute correctly; unrepresentable references are rejected; relaxation converges deterministically. | T | R02,R03 |
| TC-LD-010 | G3 | Produce deterministic static executable ELF and link maps for identical inputs. | Repeated builds in isolated directories have identical loadable bytes and normalized maps under the reproducible-build configuration. | T | R19,R20 |
| TC-LD-011 | G3 | Reject unsupported dynamic linking, PIC/PIE or TLS models rather than silently emitting incompatible code. | Driver and linker negative tests reject unsupported combinations; any supported static TLS model has a separate approved contract. | T | R03,R20 |
| TC-LD-012 | G4 | Preserve target compatibility through LTO and native LLD linking. | Full LTO and ThinLTO firmware tests execute; mismatched module profiles fail explicitly. | T,D | R09,R19 |

## 3.12 Compiler runtime and C++ support

| ID | Gate | Requirement (shall) | Acceptance factor | Method | Reference |
|---|---|---|---|---|---|
| TC-RT-001 | G2 | Inventory all runtime helper symbols generated by the supported lowering paths. | Automated symbol audit maps each generated helper to a provided runtime implementation or a documented external contract. | T,I | R09,R19 |
| TC-RT-002 | G3 | Build a native TriCore compiler-rt builtins archive for the approved freestanding ABI. | Cross-build succeeds; object architecture and ABI checks pass; no host object enters archive. | T | R19 |
| TC-RT-003 | G3 | Supply correct integer arithmetic helpers required for wide multiply, divide, remainder, conversion and shifts. | Builtins tests cover edge cases and deterministic random vectors without unresolved symbols. | T,D | R09,R19 |
| TC-RT-004 | G4 | Supply required software floating-point and conversion helpers consistent with the approved floating-point profile. | Reference vectors cover finite values and special cases; results match documented rounding and exception expectations. | T,D | R01,R09,R19 |
| TC-RT-005 | G3 | Document and support linking against a pinned compatible libc or minimal freestanding runtime without bundling proprietary libraries. | Reference image links with the documented runtime; ABI probes and symbol audit pass. | T | R03,R13,R17 |
| TC-RT-006 | G4 | Provide or document runtime support for non-lock-free atomics, if enabled, with correct multicore semantics. | Cross-core tests pass; missing required runtime is diagnosed at link time; no unsound single-core-only implementation is claimed as multicore-safe. | T,D | R01,R04,R09 |
| TC-RT-007 | G3 | Separate reset/startup initialization, CSA pool initialization, stack, data copy, BSS zeroing and device watchdog handling from compiler-rt. | Explicit startup fixture links and executes; compiler runtime does not hide board initialization. | I,D | R01,R04,R05,R16 |
| TC-CXX-001 | G4 | Compile freestanding C++ with documented language/ABI profile including integer/pointer types, classes, virtual dispatch, templates and references. | Directed C++ test corpus compiles and executes across the required optimization matrix. | T,D | R03,R19 |
| TC-CXX-002 | G4 | Define C++ name mangling, class layout, vtable and member-pointer conventions and verify compatibility with the chosen reference compiler where claimed. | Cross-compiler C++ fixtures pass for all advertised interoperable constructs; unsupported interoperability is explicitly identified. | T,I | R03,R13,R19 |
| TC-CXX-003 | G4 | Support static initialization, constructor/destructor arrays and guard/runtime hooks for the approved freestanding profile. | Explicit startup calls required initialization; class constructor and static-local fixtures execute in correct order. | T,D | R12,R19 |
| TC-CXX-004 | G4 | Document exception, RTTI, unwinding, thread-local storage and thread-safe local static support separately. | Each feature has a tested supported configuration or explicit rejection/disable instructions; no implied hosted C++ conformance. | T,I | R01,R03,R19 |

## 3.13 Debug information, diagnostics and tooling

| ID | Gate | Requirement (shall) | Acceptance factor | Method | Reference |
|---|---|---|---|---|---|
| TC-DBG-001 | G2 | Emit correct TriCore DWARF register mappings for all supported register classes and stack/frame locations. | DWARF dumps match approved mapping; independent debugger locates live scalar and pointer variables. | T,D | R03 §4.5,R12 |
| TC-DBG-002 | G2 | Emit source line, function, variable and type debug information for freestanding C. | `llvm-dwarfdump --verify` passes; debugger line stepping and source breakpoints pass on one reference board. | T,D | R12,R19 |
| TC-DBG-003 | G4 | Emit correct call frame information or document unsupported unwinding cases explicitly for CSA-based execution. | Nested call stack and interrupt-frame tests pass for advertised cases; no misleading unsupported unwind claim. | T,D | R01,R03,R12 |
| TC-DBG-004 | G4 | Support optimized debug information without corrupting generated code. | `-g` builds at O0/O2 have equivalent execution to no-debug builds; DWARF validation passes. | T | R12,R19 |
| TC-DBG-005 | G2 | Provide actionable diagnostics for invalid CPUs, ABI, constraints, unsupported features, intrinsics and code generation. | Negative tests assert diagnostic class and key text; invalid inputs produce no successful object. | T | R19,R20 |
| TC-DBG-006 | G4 | Make target limitations discoverable through documentation and versioned feature reports. | Report lists supported ISA forms, devices, ABI, debug/runtime options and known gaps consistently with tests. | T,I | R20 |

## 3.14 Computer resource, portability and quality requirements

| ID | Gate | Requirement (shall) | Acceptance factor | Method | Reference |
|---|---|---|---|---|---|
| TC-QA-001 | G1 | Build the experimental target using LLVM's normal CMake/Ninja configuration and target selection mechanisms. | Clean x86-64 Linux Release and assertions-enabled builds succeed with `LLVM_EXPERIMENTAL_TARGETS_TO_BUILD=Tricore` or the approved spelling. | T | R08,R19 |
| TC-QA-002 | G4 | Support Linux x86-64 as the release host and verify Linux AArch64 source builds. | Clean builds and target regression tests pass on both host architectures; published binary coverage is explicitly stated. | T | R20 |
| TC-QA-003 | G4 | Maintain host-independent target byte generation. | Same pinned toolchain source and input produce equivalent target loadable sections and metadata across supported hosts under deterministic flags. | T | R19,R20 |
| TC-QA-004 | G2 | Integrate regression tests using LLVM lit, FileCheck and unit-test conventions. | `check-llvm` target-specific tests and `check-clang` tests execute in CI; failures are visible and block merge. | T | R10 |
| TC-QA-005 | G3 | Integrate LLD and runtime tests into native CI targets. | `check-lld` and target builtins test jobs pass; no required test is disabled without approved disposition. | T | R10,R19 |
| TC-QA-006 | G4 | Ensure existing LLVM targets are not broken by TriCore changes. | Pinned CI baseline builds and passes relevant upstream test suites with and without experimental TriCore enabled. | T | R08,R10 |
| TC-QA-007 | G4 | Execute defined-behavior differential testing against independent execution oracles. | At least 10,000 reproducibly generated C/IR programs execute without unexplained result mismatches; failures are minimized and converted to regression tests. | T | R10,R13,R15,R20 |
| TC-QA-008 | G4 | Prevent compiler crashes, hangs and sanitizer-detected defects on the accepted test corpus. | Zero unresolved crashes, hangs, ASan/UBSan failures or machine-verifier errors in release tests. | T | R10,R20 |
| TC-QA-009 | G4 | Measure and publish compilation time and peak memory on a frozen reference corpus. | Report includes hardware, host OS, compiler build type, inputs, median/p95 time and peak RSS; regression over 20% from approved baseline requires review. | A | R20 |
| TC-QA-010 | G4 | Support reproducible builds without embedding uncontrolled host paths, wall-clock timestamps or random seeds in release outputs. | Repeated isolated builds compare expected deterministic artifacts; non-deterministic debug fields have documented normalization. | T | R19,R20 |
| TC-QA-011 | G4 | Maintain an explicit known-issues register with severity, affected requirements and release impact. | No open correctness or ABI blocker is accepted as a passing gate; all deferred items are outside the approved scope or formally rebaselined. | I | R20 |

## 3.15 Hardware verification and integration

All hardware tests require independently reviewed wiring, voltage compatibility, board revision, firmware memory map, watchdog policy, clock configuration and a recoverable programming/debug procedure. The compiler shall not assume a particular proprietary flashing tool. If no validated FOSS flashing method exists, that limitation must be reported separately from compiler correctness.

| ID | Gate | Requirement (shall) | Acceptance factor | Method | Reference |
|---|---|---|---|---|---|
| TC-HW-001 | G0 | Define reference hardware configurations for TC334 Lite and TC375 Lite. | Record exact MCU marking, stepping, board revision, power/debug interface, documentation and test equipment. | I | R05-R07,R16 |
| TC-HW-002 | G2 | Execute an independently checked bare-metal startup and C smoke test on both reference boards. | Flash/load procedure reproducible; startup, initialized data, zeroed BSS, stack, CSA and return/result reporting pass. | D | R01,R04,R16 |
| TC-HW-003 | G3 | Build and execute both boards' reference firmware using Clang, integrated assembler, LLD and approved runtime. | Build log proves no external GNU compiler/assembler/linker in native flow; output checksum and hardware result pass. | T,D | R16,R19 |
| TC-HW-004 | G4 | Exercise GPIO outputs and inputs, user LEDs and buttons using documented board mappings. | Logic analyzer or external fixture verifies expected patterns and input transitions; mappings verified against board documentation. | D | R05,R16 |
| TC-HW-005 | G4 | Exercise an onboard analog input and a jumper-based timer/PWM-to-capture loopback where hardware permits. | ADC response and capture period/duty agree with independent instrumentation within board-specific tolerances frozen before test execution. | D | R05,R16 |
| TC-HW-006 | G4 | Exercise interrupt/trap entry, nested handling and controlled recovery in an isolated fixture. | Expected handler sequence, register sentinels and context-balance checks pass; watchdog/reset recovery is documented. | D | R01,R04,R16 |
| TC-HW-007 | G4 | Exercise CAN communication on a board with a documented transceiver and an external CAN test interface. | Known frame sequence, payload and timing tolerance pass; firmware uses independently reviewed peripheral driver or fixture. | D | R05,R16 |
| TC-HW-008 | G4 | Exercise TC375 independently programmable application CPUs and inter-core synchronization. | Each verified application CPU runs a distinct test workload; shared-memory counter, barriers and inter-core notification tests pass; checker cores are not counted as application CPUs. | D | R04,R05,R16 |
| TC-HW-009 | G4 | Verify volatile peripheral access, memory ordering and representative optimized control/DSP workloads on both boards. | Register traces and numerical outputs match pinned reference behavior under the optimization matrix. | T,D | R01,R04,R16 |
| TC-HW-010 | G4 | Retain reproducible hardware evidence and identify untested device-specific behaviors. | Logs include firmware hash, compiler flags, stepping, test fixture revision, measurements and result; no extrapolated physical validation claim. | I | R20 |
| TC-HW-011 | G4 | Demonstrate bidirectional GNU/LLVM EABI object interoperability on actual silicon. | Both boards execute mixed-object C fixtures for scalar, aggregate, variadic, nested and indirect calls with matching results. | D | R03,R13,R16 |
| TC-HW-012 | G4 | Validate optional emulator support against the relevant ISA subset and hardware. | Differential CPU test outcomes are compared to hardware; unsupported emulator instructions/devices are identified and not treated as proof of correctness. | A,D | R15,R16 |

## 3.16 Documentation, provenance, configuration management and qualification boundary

| ID | Gate | Requirement (shall) | Acceptance factor | Method | Reference |
|---|---|---|---|---|---|
| TC-CM-001 | G0 | Establish license provenance for all added source, generated tables, tests and imported artifacts. | Every imported item has license and origin; incompatible GPL implementation code is not incorporated into Apache-licensed LLVM source. | I | R14,R17 |
| TC-CM-002 | G0 | Use external GNU tools as independently invoked validation oracles, not as undocumented source donors. | Build dependency and source audit demonstrates separation; test fixture licenses are reviewed. | I | R13,R17 |
| TC-CM-003 | G1 | Associate implementation changes with stable requirement identifiers and exact source references. | Each target-specific commit or linked change record includes `Req:` and `Reference:` metadata; generated-source provenance retained. | I,T | R20 |
| TC-CM-004 | G1 | Make generated artifacts reproducible from versioned source records and scripts. | Regeneration followed by diff produces no unexplained changes; hashes and tool versions are recorded. | T | R20 |
| TC-CM-005 | G2 | Provide build, use, target naming, ABI, limitations and test documentation for the Linux command-line workflow. | An independent clean-host run follows instructions to compile and inspect a reference program. | D,I | R11,R19,R20 |
| TC-CM-006 | G3 | Provide example startup, linker, compile, link and image-conversion commands for both hardware fixtures. | Fresh clone builds both examples without Eclipse, proprietary IDE or unstated path configuration. | T | R16,R20 |
| TC-CM-007 | G4 | Provide a versioned release manifest, SBOM or equivalent dependency inventory, test results and artifact hashes. | Release package is independently auditable and verifies checksum and dependency metadata. | I,T | R17,R20 |
| TC-CM-008 | G4 | Separate functional correctness evidence from tool qualification evidence. | Release documentation states no ISO 26262 qualification or ASIL capability claim for compiler unless supported by a separately approved qualification process. | I | R18,R20 |
| TC-CM-009 | G4 | Preserve requirements, tests, configuration and anomaly records suitable for later tool-confidence evaluation. | Trace report links requirements, implementation, verification evidence, environment and unresolved anomalies. | I | R18,R20 |
| TC-CM-010 | G5 | Meet applicable LLVM experimental target submission requirements, including maintainers, documentation, testing and RFC. | Upstream readiness checklist is reviewed against pinned/current developer policy; submission materials and public CI evidence are available. | I,T | R08 |
| TC-CM-011 | G5 | Minimize changes to generic LLVM components and explain all required changes outside target-owned directories. | Review report documents rationale, affected targets and cross-target regression coverage for each generic change. | I,T | R08,R19 |
| TC-CM-012 | G5 | Define maintainership, regression triage and support commitments for the proposed upstream target. | Named maintainer or maintainer group and CI/issue ownership are documented; upstream acceptance is not represented as guaranteed. | I | R08 |

# 4. Qualification provisions

## 4.1 Verification approach

Every mandatory requirement has an acceptance factor in section 3. Verification is conducted against pinned tools, approved source records and the relevant gate. A test which merely assembles and disassembles using two components generated from the same TableGen definition does not independently establish correct ISA encoding. A GNU/QEMU mismatch is an anomaly, not automatic evidence that LLVM is wrong; the controlling specification and silicon evidence resolve the conflict.

The verification team shall use these independent evidence classes:

| Evidence | Purpose | Independence limit |
|---|---|---|
| Specification-derived golden encodings | ISA field and byte correctness | Reviewed manually or generated from independently reviewed equations |
| GNU assembler/object tools | Encoding, relocation and syntax comparison | GNU defects and version-specific extensions must be considered |
| GNU C/C++ compiler | ABI and differential execution | Compiler-specific behavior is not necessarily normative |
| LLVM regression tests | Regression prevention and internal invariants | Does not by itself establish hardware correctness |
| ISA emulator | Large-scale deterministic execution | Only validated instruction subset; not a timing or peripheral oracle |
| TC334/TC375 silicon | Final execution and ABI confirmation | Limited to tested devices/steppings and configurations |

## 4.2 Acceptance test suite allocation

| Suite ID | Scope | Primary requirement families | Required gate |
|---|---|---|---|
| ATS-00 | Reference, licensing, inventory and baseline audit | SYS, DEV, ISA, ABI, CM | G0 |
| ATS-01 | Triple, parser, CPU, device and feature selection | SEL, DEV | G1/G2/G4 |
| ATS-02 | All legal instruction forms, negative encodings and width selection | ISA, MC | G1/G4 |
| ATS-03 | Object format, flags, symbol and relocation registry | ELF, MC | G1/G3/G4 |
| ATS-04 | Data layout, frontend, generic IR and inline asm | IR, CG | G2/G4 |
| ATS-05 | EABI, CSA, stack and cross-toolchain calls | ABI, HW | G2/G4 |
| ATS-06 | FPU, DSP, intrinsics and atomics | EXT, RT | G2/G4 |
| ATS-07 | LLD, scripts, overflow, archives and LTO | LD, ELF, SEL | G3/G4 |
| ATS-08 | Runtime, C++ and debug info | RT, CXX, DBG | G2/G3/G4 |
| ATS-09 | Code size, scheduling and silicon errata | OPT, DEV | G2/G4 |
| ATS-10 | CI, fuzzing, differential tests and portability | QA, MC | G1-G4 |
| ATS-11 | Hardware startup, peripherals, multicore and mixed objects | HW, ABI, EXT | G2/G3/G4 |
| ATS-12 | Release provenance, documentation and upstream readiness | CM, SYS | G0-G5 |

## 4.3 Required verification matrix

| Dimension | Mandatory coverage |
|---|---|
| ISA | TC1.6.2 application-core profile; explicit negative tests for unavailable extensions and unsupported versions |
| CPU | `tc162p`, `-march=tc162`, all approved exact device aliases |
| Boards | TC334 Lite, TC375 Lite, recorded stepping and board revision |
| Host | Linux x86-64; Linux AArch64 source build at G4 |
| Language | Assembly, LLVM IR, freestanding C; freestanding C++ at G4 |
| Optimization | O0, O1, O2, O3, Os, Oz; debug/no-debug; LTO/ThinLTO at G4 |
| ABI | LLVM caller/LLVM callee, GNU/GNU control, LLVM/GNU and GNU/LLVM |
| Assembly | LLVM MC and pinned GNU assembler on shared syntax subset |
| Link | GNU linker interoperability and native LLD; mixed object/archive inputs |
| Runtime | Compiler-rt builtins, approved freestanding libc or fixture, explicit startup |
| Execution | Hardware; validated emulator subset where available |
| Negative testing | Unknown selection, illegal operands, unavailable instructions, malformed objects, relocation overflow, incompatible ABI, unsupported language features |

Full Cartesian expansion is not necessary for every test. ABI and architecture-critical cases must cover the relevant combinations explicitly; other cases may use documented pairwise selection. No pairwise reduction may omit a required board, optimization level, caller/callee direction, or instruction/relocation form. Freeze the matrix before executing a release campaign.

## 4.4 Instruction-form acceptance algorithm

For each legal form in the reviewed inventory:

1. Select at least one manually verified golden byte sequence and record reference section/page, encoding figure and operand values.
2. Test register boundaries, register-pair alignment, immediate minimum/maximum, zero and representative interior values, and illegal adjacent values.
3. Test all finite operand combinations when practicable; otherwise record the coverage method, seed, equivalence classes and why the reduction is sufficient.
4. Assemble with LLVM and compare to the independent golden bytes; compare with GNU for the shared syntax subset.
5. Decode the bytes with LLVM, check the expected mnemonic/operands and reassemble with explicit form selection.
6. Test ISA/feature rejection where applicable, reserved bit patterns, truncation and mixed-width boundaries.
7. If selected by codegen or intrinsic, verify semantic execution with boundary inputs on a validated execution oracle and representative hardware. Privileged instructions require a controlled fixture; unexecuted forms must retain an explicit evidence status.
8. Record pass/fail/blocked status separately for encode, decode, semantic execution and codegen exposure.

One mnemonic with multiple encodings is multiple forms. Pseudos and aliases are tracked separately. The denominator is the reviewed TC1.6.2P legal encoding inventory, not the number implemented or the number of names in an existing compiler. Unsupported optional architectural extensions receive a separate denominator and rejection tests.

## 4.5 Relocation acceptance algorithm

For each approved static relocation, define the exact field layout, symbol/addend/place equation, signedness, scaling, alignment, overflow and any paired-relocation behavior. Test local/global symbols, cross-section references, undefined symbol resolution, zero and nonzero addends, exact limits and one-past-limit errors. Compare linked bytes independently using approved equations and GNU tools where applicable. Exercise the final image on hardware where the relocated value is consumed. Do not use a relocation enum name as proof that its equation is correct.

## 4.6 EABI acceptance fixtures

A frozen fixture generator shall exercise scalar and aggregate type widths/alignment; signed/unsigned extension; data/address argument banks; exhausted register banks; stack slots; return registers and hidden return buffers; variadics; function pointers; recursive and nested calls; dynamic stack allocation; register preservation; inline assembly; and interrupt/context interactions where applicable. Separate caller and callee translation units prevent same-compiler assumptions from hiding ABI defects. The independent GNU/GNU control must pass before evaluating mixed pairs. Inspect externally visible layouts and machine registers in addition to checking program results.

## 4.7 Hardware test procedure and evidence

For each physical test run, record:

- Board and MCU identity, stepping, fixture and wiring revision, voltage and clock configuration.
- Compiler, assembler, linker, runtime and startup commit/hash, complete flags, ELF SHA-256 and symbol/map files.
- Programming/debugger method, reset conditions and expected result independent of compiler output.
- Raw measurement/log, tolerance and its engineering basis, pass/fail status and anomaly identifier if needed.

The hardware harness may use GPIO, ADC, timer capture, CAN and a serial/debug result channel. Exact pins and tolerances shall be established from verified board documentation before running the relevant test. A board may not be substituted silently. Safety-critical or destructive fault experiments are excluded from this baseline.

## 4.8 Gate exit criteria

| Gate | Exit condition |
|---|---|
| G0: baselined | Normative references acquired and reviewed; ISA and ABI inventories approved; initial device registry and existing-backend audit completed; all G0 requirements pass. |
| G1: MC/object | Enabled MC subset has independently verified encoding/decoding and object output; all G1 requirements pass; incomplete instruction forms tracked explicitly. |
| G2: codegen/EABI | Freestanding C/IR, core and chip selection, ABI fixtures and smoke programs pass; both boards execute baseline code; all G0-G2 requirements pass. |
| G3: native linking | Complete native LLVM build flow produces and runs both reference firmware images; approved G3 relocation subset and runtime pass; all G0-G3 requirements pass. |
| G4: release candidate | 100% approved TC1.6.2P legal encoding forms and approved static relocation types covered; all mandatory tests and device-registry requirements pass; no unresolved correctness blockers; G0-G4 requirements pass. |
| G5: upstream-ready | Maintainers, documentation, RFC, generic change review and upstream policy/test checklist complete; all requirements pass. Upstream merge remains an external decision. |

### Quantitative final acceptance factors

| Metric | Threshold | Denominator / interpretation |
|---|---|---|
| Requirement trace coverage | 100% | All mandatory requirements due at current gate |
| Requirement verification pass | 100% | All mandatory requirements due at current gate; blocked is not pass |
| ISA encoding coverage | 100% at G4 | Independently reviewed legal TC1.6.2P forms |
| ISA decode coverage | 100% at G4 | Same inventory, including alias policy |
| Static relocation coverage | 100% at G4 | Approved static registry, not dynamic/unsupported extension types |
| Device alias coverage | 100% at G4 | All approved exact TC3xx device aliases |
| ABI fixture pass | 100% | Frozen matrix including bidirectional mixed-toolchain cases |
| Regression pass | 100% | Required applicable tests; exclusions justified before baseline |
| Differential tests | At least 10,000 | Reproducibly generated defined-behavior programs, zero unexplained mismatches |
| Parser/decoder fuzz inputs | At least 100,000 each | Deterministic generated campaigns, zero unresolved crash/hang/sanitizer failures |
| Hardware reference platforms | 2 of 2 | TC334 Lite and TC375 Lite |
| Open release-blocking defects | 0 | Correctness, ABI, required errata, unsafe emission, missing required evidence |
| Code size/time regression review | Required above stated thresholds | Engineering review trigger, not a correctness waiver |

The numerical thresholds are project acceptance policies, not manufacturer or ISO 26262 requirements. They do not establish absence of compiler defects or tool qualification.

# 5. Requirements traceability

## 5.1 Trace record schema

Each requirement shall have an implementation trace record with the following fields. The implementation may use YAML, TSV, JSON or another reviewable text format. The ledger shall be machine-validated and generated into a human-readable report.

```yaml
requirement_id: TC-MC-003
acceptance_factor_id: AF-TC-MC-003
gate: G1
status: proposed # proposed | approved | implemented | verified | failed | blocked | superseded
references:
  - id: R02
    revision: null # Must be acquired and recorded before acceptance
    locator: null  # Exact section, page, encoding figure
    document_sha256: null
implementation:
  commits: []
  paths: []
verification:
  method: [T]
  test_ids: []
  evidence_paths: []
  result: not_run
  tool_manifest: null
  reviewer: null
anomalies: []
```

`null`, `not_run`, and empty lists are intentional placeholders in this example. They are unacceptable for verified requirements where the field is applicable. A test may trace to multiple requirements; a requirement may require multiple tests. Tests have their own stable IDs, independently of file names.

## 5.2 Traceability matrix by requirement family

| Requirement family | Primary implementation area (illustrative) | Primary evidence suite |
|---|---|---|
| SYS | Build manifests, scope and documentation | ATS-00, ATS-12 |
| SEL, DEV | Triple/TargetParser, Clang driver, subtarget, device registry | ATS-01 |
| ISA, MC | TableGen, AsmParser, MCTargetDesc, Disassembler | ATS-02 |
| IR | Clang target info, LLVM data layout, IR lowering | ATS-04 |
| ABI | Calling convention, register info, frame lowering, call lowering | ATS-05 |
| CG | Instruction selection, legalization, register allocation interfaces | ATS-04 |
| EXT | Intrinsics, frontend builtins, feature-aware lowering | ATS-06 |
| OPT | Scheduling, peepholes, errata pass/profile | ATS-09 |
| ELF | BinaryFormat, MC ELF writer, Object and object tools | ATS-03 |
| LD | LLD ELF target and relocation processing | ATS-07 |
| RT, CXX | compiler-rt, C++ ABI integration, runtime fixtures | ATS-08 |
| DBG | DWARF mapping, CFI, frontend/backend debug | ATS-08 |
| QA | lit/FileCheck, CI, fuzzing and differential harness | ATS-10 |
| HW | Separate board fixtures and hardware runners | ATS-11 |
| CM | Git, reference manifest, verification records and release packaging | ATS-12 |

## 5.3 Proposed implementation repository layout (informative)

This layout is illustrative rather than an exact patch prescription. Existing LLVM directory and class naming conventions take precedence after the G0 audit. Keep generic compiler code in the LLVM monorepo and board-specific fixtures in a separate validation subtree or companion repository.

```text
llvm-project/
  llvm/
    include/llvm/TargetParser/          # target naming and architecture integration
    include/llvm/BinaryFormat/          # ELF definitions and relocations
    lib/Target/Tricore/                 # final capitalization per LLVM review
      TargetInfo/
      MCTargetDesc/
      AsmParser/
      Disassembler/
      Tricore*.td
      TricoreISelLowering.cpp
      TricoreFrameLowering.cpp
    test/MC/Tricore/
    test/CodeGen/Tricore/
    test/DebugInfo/Tricore/
  clang/
    lib/Basic/Targets/
    lib/Driver/ToolChains/
    test/Driver/
    test/CodeGen/
  lld/ELF/Arch/
  lld/test/ELF/
  compiler-rt/lib/builtins/
  compiler-rt/test/builtins/
validation/                            # separate project-controlled repository or subtree
  references/                          # manifests, not unauthorized vendor PDF copies
  requirements/                        # SRS and trace ledger
  inventories/                         # ISA, relocations, devices, errata
  oracles/                             # external tool invocation wrappers
  tests/abi/
  tests/differential/
  boards/tc334-lite/
  boards/tc375-lite/
  reports/
```

Suggested build command after integration (not currently validated):

```sh
cmake -S llvm -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DLLVM_ENABLE_ASSERTIONS=ON \
  -DLLVM_TARGETS_TO_BUILD=Native \
  -DLLVM_EXPERIMENTAL_TARGETS_TO_BUILD=Tricore \
  -DLLVM_ENABLE_PROJECTS='clang;lld'
cmake --build build
```

`Tricore` is a proposed internal CMake spelling, subject to the actual target registration; TC-QA-001 accepts the approved spelling. Cross-building compiler-rt requires a separate target-runtime configuration, not simply enabling a host compiler-rt build.

# 6. Notes and release governance

## 6.1 Open decisions and acquisition blockers

| Decision ID | Item | Required resolution | Gate |
|---|---|---|---|
| DEC-001 | Exact upstream baseline and reuse strategy | Audit tricore-oss and other candidates for license, commits, tests, completeness and maintainability. | G0 |
| DEC-002 | TC1.6.2 ISA Volume 2 | Manufacturer index lists manual; direct PDF inaccessible during drafting. Obtain legitimate full copy, verify revision and complete inventory before G0 acceptance. | G0 |
| DEC-003 | Modern EABI details | Resolve TC1.6.2 ELF flags, relocation extensions, GNU divergence and ABI profile against authoritative or reviewed independent evidence. | G0 |
| DEC-004 | Device alias inventory | Confirm exact commercial TC3xx devices, application CPU variants, compiler-relevant features and stepping-specific errata. | G0/G4 |
| DEC-005 | CPU/ISA names | Proposed LLVM-style `-march=tc162`, `-mcpu=tc162p`, exact chip aliases; approve canonical triple and internal capitalization after existing-backend audit. | G0 |
| DEC-006 | Pipeline timing and errata | Determine access to implementation-specific scheduling/optimization guidance and any restricted errata; use conservative scheduling where valid, block claims lacking evidence. | G0/G4 |
| DEC-007 | FPU, C++ and optional EABI profiles | Approve exact floating, alternate calling model, exception/unwind and C++ compatibility policy. | G0/G4 |
| DEC-008 | Flash and debug | Verify recoverable hardware programming/debug procedures on both boards; independently establish FOSS tooling availability. | G2 |
| DEC-009 | Quantitative baseline | Freeze corpus, tolerances, seeds and benchmark baseline; proposed thresholds in this SRS require project approval. | G0/G4 |
| DEC-010 | Target-wide libc/startup selection | Choose compatible permissively licensed runtime fixtures and verify GNU-library interoperability. | G3 |

## 6.2 Change control

Requirements are approved and baselined before implementation acceptance. Any scope change, new ISA, device alias, ABI profile, numerical criterion or release-gate waiver requires a versioned change record with impact on dependent requirements, tests, documentation and previously accepted artifacts. A change to accepted instruction encodings or ABI cannot be treated as a cosmetic refactor. Superseded IDs remain in history.

Proposed commit format:

```text
[TriCore][MC] Implement <instruction form or subsystem>

Req: TC-MC-003, TC-MC-004
Reference: <document identifier and revision>, <section/page/encoding>
Tests: <test IDs and commands>
```

Each change should be atomic, independently reviewable and accompanied by appropriate regression coverage. References shall use the manufacturer document number first when one is available.

## 6.3 Acronyms

ABI: Application Binary Interface; AURIX: Infineon automotive microcontroller family; CSA: Context Save Area; DSP: Digital Signal Processing; EABI: Embedded Application Binary Interface; ELF: Executable and Linkable Format; FPU: Floating-Point Unit; HIL: Hardware-in-the-Loop; IR: Intermediate Representation; ISA: Instruction Set Architecture; LLD: LLVM linker; LTO: Link-Time Optimization; MC: Machine Code layer; MIR: Machine Intermediate Representation; MMIO: Memory-Mapped I/O; SIL: Software-in-the-Loop; SRS: Software Requirements Specification; TSV: Tab-Separated Values.

## 6.4 Document status

This document defines a proposed engineering acceptance baseline. It does not assert that a TriCore backend has been implemented, compiled, verified, submitted upstream, qualified under ISO 26262, or exercised on actual boards. No instruction count, relocation numeric ID, register ABI detail, device ordering code or silicon workaround has been invented to fill a source gap. The implementation project must resolve the named acquisition blockers and produce the evidence specified herein.
