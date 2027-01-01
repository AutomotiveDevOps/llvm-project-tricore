## The assembler takes the 16-bit form when there is one. .code16 and .code32
## select the length of the next instruction only. Reference: TC-MC-008.

# RUN: llvm-mc -triple=tricore -mcpu=tc162p -show-encoding %s | FileCheck %s

# CHECK: add %d1, %d3 # encoding: [0x42,0x31]
  add %d1, %d3
# CHECK: add %d1, %d3 # encoding: [0x42,0x31]
  add %d1, %d1, %d3
# CHECK: add %d15, %d1, %d3 # encoding: [0x1a,0x31]
  add %d15, %d1, %d3
# CHECK: add %d1, %d1, %d3 # encoding: [0x0b,0x31,0x00,0x10]
  .code32
  add %d1, %d3
# CHECK: add %d1, %d4 # encoding: [0x42,0x41]
  add %d1, %d4
# CHECK: ld.w %d1, [%a2] # encoding: [0x54,0x21]
  ld.w %d1, [%a2]0
# CHECK: ld.w %d1, [%a2+] # encoding: [0x44,0x21]
  ld.w %d1, [%a2+]4
# CHECK: ld.w %d1, [%a2+]8 # encoding: [0x09,0x21,0x08,0x01]
  ld.w %d1, [%a2+]8
# CHECK: ld.w %d1, [%a2]511 # encoding: [0x09,0x21,0x3f,0x79]
  ld.w %d1, [%a2]511
# CHECK: ld.w %d1, [%a2]600 # encoding: [0x19,0x21,0x18,0x90]
  ld.w %d1, [%a2]600
# CHECK: ld.d %e2, [%a4]0 # encoding: [0x09,0x42,0x40,0x09]
  ld.d %d2/%d3, [%a4]
# CHECK: ld.da %a4, [%sp]8 # encoding: [0x09,0xa4,0xc8,0x09]
  ld.da %a4/%a5, [%a10]8
# CHECK: crc32b.w %d1, %d2, %d3
  CRC32 %D1, %D2, %D3
