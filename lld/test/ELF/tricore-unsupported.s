# REQUIRES: tricore
## Dynamic linking, thread-local data, the PCP and damaged input are errors.
## Reference: TC-LD-011, TC-ELF-010.

# RUN: rm -rf %t && split-file %s %t && cd %t
# RUN: llvm-mc -triple=tricore -mcpu=tc162p -filetype=obj a.s -o a.o
# RUN: not ld.lld --threads=1 -shared a.o -o bad 2>&1 | FileCheck %s --check-prefix=PIC
# RUN: not ld.lld --threads=1 -pie a.o -o bad 2>&1 | FileCheck %s --check-prefix=PIC
# PIC: error: -shared and -pie are not supported on TriCore

# RUN: not ld.lld --threads=1 a.o -o bad 2>&1 | FileCheck %s --implicit-check-not=error:
# RUN: not ls bad
# CHECK: error: a.o:(.text+0x0): relocation R_TRICORE_HI against thread-local symbol tls is not supported
# CHECK: error: a.o:(.text+0x8): relocation R_TRICORE_PCPHI is for the PCP, which is not supported
# CHECK: error: a.o:(.text): relocation R_TRICORE_32ABS at offset 0xE is outside the section
# CHECK: error: a.o:(.text+0x4): relocation R_TRICORE_24REL against ifunc symbol ifunc is not supported

# RUN: yaml2obj so.yaml -o so.so
# RUN: llvm-mc -triple=tricore -mcpu=tc162p -filetype=obj empty.s -o empty.o
# RUN: not ld.lld --threads=1 empty.o so.so -o bad 2>&1 | FileCheck %s --check-prefix=SO
# SO: error: so.so: dynamic linking is not supported on TriCore

# RUN: yaml2obj unknown.yaml -o unknown.o
# RUN: not ld.lld --threads=1 unknown.o -o bad 2>&1 | FileCheck %s --check-prefix=UNKNOWN
# UNKNOWN: error: unknown.o:(.text+0x0): unknown relocation (21) against symbol _start

#--- a.s
.globl _start
_start:
  movh %d0, 0
  .reloc 0, R_TRICORE_HI, tls
  call ifunc
  .word 0
  .reloc 8, R_TRICORE_PCPHI, _start
  .word 0
  .reloc 14, R_TRICORE_32ABS, _start
.type ifunc, @gnu_indirect_function
.globl ifunc
ifunc:
.section .tdata,"awT",@progbits
.globl tls
tls: .word 0

#--- empty.s
.globl _start
_start:

#--- so.yaml
--- !ELF
FileHeader:
  Class:   ELFCLASS32
  Data:    ELFDATA2LSB
  Type:    ET_DYN
  Machine: EM_TRICORE
  Flags:   [ EF_TRICORE_V1_6_2 ]
DynamicSymbols: []

#--- unknown.yaml
--- !ELF
FileHeader:
  Class:   ELFCLASS32
  Data:    ELFDATA2LSB
  Type:    ET_REL
  Machine: EM_TRICORE
  Flags:   [ EF_TRICORE_V1_6_2 ]
Sections:
  - Name:    .text
    Type:    SHT_PROGBITS
    Flags:   [ SHF_ALLOC, SHF_EXECINSTR ]
    Content: '00000000'
  - Name: .rela.text
    Type: SHT_RELA
    Info: .text
    Relocations:
      - Offset: 0
        Symbol: _start
        Type:   21
Symbols:
  - Name:    _start
    Section: .text
    Binding: STB_GLOBAL
