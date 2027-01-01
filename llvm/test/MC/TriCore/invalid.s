## Reference: TC-MC-004, TC-SEL-003.

# RUN: not llvm-mc -triple=tricore -mcpu=tc162p %s -o /dev/null 2>&1 \
# RUN:   | FileCheck %s --implicit-check-not=error:
# RUN: not llvm-mc -triple=tricore %s -o /dev/null 2>&1 \
# RUN:   | FileCheck %s --check-prefix=NOCPU

# NOCPU: error: no TriCore CPU selected; use -mcpu

# CHECK: [[#@LINE+1]]:3: error: unrecognized instruction mnemonic
  foo %d1
# CHECK: [[#@LINE+1]]:17: error: expected an immediate in the range [-256, 255]
  add %d1, %d2, 256
# CHECK: [[#@LINE+1]]:16: error: expected an immediate in the range [0, 511]
  or %d1, %d2, -1
# CHECK: [[#@LINE+1]]:3: error: too few operands for instruction
  add %d1
# CHECK: [[#@LINE+1]]:8: error: invalid register name
  ld.d %e1, [%a2]
# CHECK: [[#@LINE+1]]:8: error: invalid register pair
  ld.d %d3/%d4, [%a2]
# CHECK: [[#@LINE+1]]:9: error: expected an even address register
  ld.da %a3, [%a2]
# CHECK: [[#@LINE+1]]:14: error: expected an address register
  ld.w %d1, [%d2]
# CHECK: [[#@LINE+1]]:13: error: unknown relocation specifier
  movh %d1, up:sym
# CHECK: [[#@LINE+1]]:18: error: expected an immediate in the range [-32768, 32767]
  ld.w %d1, [%a2]hi:sym
# CHECK: [[#@LINE+1]]:13: error: expected a symbol, or an address in the first 16 KiB of a segment
  ld.w %d1, 0x4000
# CHECK: [[#@LINE+1]]:32: error: expected an immediate in the range [0, 1]
  madd.h %e2, %e4, %d6, %d7ul, 2
# CHECK: [[#@LINE+2]]:3: error: no instruction with this name and length
  .code32
  jz %d3, sym
