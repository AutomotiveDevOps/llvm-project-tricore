# REQUIRES: tricore
## The first and the last value of each field link, and the next ones do not.
## Reference: TriCore EABI v2.9, 4.4.1; TC-LD-004, TC-QLF-019.

# RUN: rm -rf %t && split-file %s %t && cd %t
# RUN: llvm-mc -triple=tricore -mcpu=tc162p -filetype=obj a.s -o a.o

# RUN: ld.lld a.o -o lo -Ttext=0x80010000 \
# RUN:   --defsym=b15=0x80008000 --defsym=b24=0xa0000000 \
# RUN:   --defsym=abs18=0xd0000000 --defsym=s16=0x6fff8000 --defsym=s10=0x6ffffe00
# RUN: ld.lld a.o -o hi -Ttext=0x80010000 \
# RUN:   --defsym=b15=0x80017ffe --defsym=b24=0xa01ffffe \
# RUN:   --defsym=abs18=0xd0003fff --defsym=s16=0x70007fff --defsym=s10=0x700001ff

# RUN: not ld.lld --threads=1 a.o -o bad -Ttext=0x80010000 \
# RUN:   --defsym=b15=0x80007ffe --defsym=b24=0xa0200000 \
# RUN:   --defsym=abs18=0xd0004000 --defsym=s16=0x6fff7fff --defsym=s10=0x6ffffdff \
# RUN:   2>&1 | FileCheck %s --check-prefix=LOW --implicit-check-not=error:
# RUN: not ls bad

# LOW: error: a.o:(.text+0x0): relocation R_TRICORE_15REL out of range: -32770 is not in [-32768, 32767]; references 'b15'
# LOW: error: a.o:(.text.b+0x0): relocation R_TRICORE_24ABS: address 0xA0200000 is not in the first 2 MiB of a 256 MiB segment; references 'b24'
# LOW: error: a.o:(.text.c+0x0): relocation R_TRICORE_18ABS: address 0xD0004000 is not in the first 16 KiB of a 256 MiB segment; references 'abs18'
# LOW: error: a.o:(.text.d+0x0): relocation R_TRICORE_16SM out of range: -32769 is not in [-32768, 32767]; references 's16'
# LOW: error: a.o:(.text.e+0x0): relocation R_TRICORE_10SM out of range: -513 is not in [-512, 511]; references 's10'

# RUN: not ld.lld --threads=1 a.o -o bad -Ttext=0x80010000 \
# RUN:   --defsym=b15=0x80018000 --defsym=b24=0xafffffff \
# RUN:   --defsym=abs18=0xdfffffff --defsym=s16=0x70008000 --defsym=s10=0x70000200 \
# RUN:   2>&1 | FileCheck %s --check-prefix=HIGH --implicit-check-not=error:

# HIGH: error: a.o:(.text+0x0): relocation R_TRICORE_15REL out of range: 32768 is not in [-32768, 32767]; references 'b15'
# HIGH: error: a.o:(.text.b+0x0): improper alignment for relocation R_TRICORE_24ABS: 0x{{F*}}AFFFFFFF is not aligned to 2 bytes
# HIGH: error: a.o:(.text.b+0x0): relocation R_TRICORE_24ABS: address 0xAFFFFFFF is not in the first 2 MiB of a 256 MiB segment; references 'b24'
# HIGH: error: a.o:(.text.c+0x0): relocation R_TRICORE_18ABS: address 0xDFFFFFFF is not in the first 16 KiB of a 256 MiB segment; references 'abs18'
# HIGH: error: a.o:(.text.d+0x0): relocation R_TRICORE_16SM out of range: 32768 is not in [-32768, 32767]; references 's16'
# HIGH: error: a.o:(.text.e+0x0): relocation R_TRICORE_10SM out of range: 512 is not in [-512, 511]; references 's10'

## An odd branch target.
# RUN: not ld.lld --threads=1 a.o -o bad -Ttext=0x80010000 \
# RUN:   --defsym=b15=0x80010001 --defsym=b24=0xa0000000 \
# RUN:   --defsym=abs18=0xd0000000 --defsym=s16=0x70000000 --defsym=s10=0x70000000 \
# RUN:   2>&1 | FileCheck %s --check-prefix=ODD --implicit-check-not=error:
# ODD: error: a.o:(.text+0x0): improper alignment for relocation R_TRICORE_15REL: 0x1 is not aligned to 2 bytes

#--- a.s
.globl _start
_start:
  jeq %d1, %d2, b15
.section .text.b,"ax",@progbits
  calla b24
.section .text.c,"ax",@progbits
  ld.w %d1, abs18
.section .text.d,"ax",@progbits
  ld.w %d1, [%a0]sm:s16
.section .text.e,"ax",@progbits
  ld.d %e2, [%a0]sm:s10
.globl _SMALL_DATA_
.set _SMALL_DATA_, 0x70000000
