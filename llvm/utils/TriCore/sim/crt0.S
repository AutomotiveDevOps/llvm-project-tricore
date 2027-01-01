//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Startup code for test programs on CPU0 of a TC375. It keeps the clock after
// reset and turns the watchdogs off, so it is not for products.
//
// The program ends in WAIT at exit_table + 8 * code. The code is the result of
// main(), or 128 + 16 * class + TIN after a trap (a TIN above 15 gives 15). See
// volume 1 of the TC1.6.2 core architecture manual, chapter 4 for the context
// save areas and chapter 6 for the trap vectors.
//
//===----------------------------------------------------------------------===//

  .macro address reg, symbol
  movh.a \reg, hi:\symbol
  lea \reg, [\reg]lo:\symbol
  .endm
  .macro value reg, symbol
  movh \reg, hi:\symbol
  addi \reg, \reg, lo:\symbol
  .endm
  // The link word of a context save area: segment to bits 19:16, offset bits
  // 21:6 to bits 15:0.
  .macro link to, from, scratch
  extr.u \to, \from, 28, 4
  sh \to, \to, 16
  extr.u \scratch, \from, 6, 16
  or \to, \scratch
  .endm

  .section .text.start,"ax",@progbits
  .globl _start
_start:
  // Supervisor mode, interrupt stack, write access to the global registers, no
  // call depth counting.
  mov %d0, 0xb7f
  mtcr 0xfe04, %d0              // PSW
  isync
  address %a10, __stack_end
  mov %d0, 0
  mtcr 0xfe00, %d0              // PCXI
  isync

  // Link the context save areas. %d1 is the link to the area at %a15.
  address %a15, __csa_start
  value %d2, __csa_end
  mov %d3, 0                    // the last link
  mov.d %d0, %a15
1:
  link %d1, %d0, %d4
  st.w [%a15]0, %d3
  mov %d3, %d1
  addi %d0, %d0, 64
  lea %a15, [%a15]64
  jlt.u %d0, %d2, 1b
  mtcr 0xfe38, %d3              // FCX: the newest area is the head
  // The last three areas are left for the trap handler.
  value %d0, __csa_start+128
  link %d1, %d0, %d4
  mtcr 0xfe3c, %d1              // LCX
  isync

  // CON0 of the watchdogs of CPU0 and of the system.
  movh.a %a4, hi:0xf003624c
  lea %a4, [%a4]lo:0xf003624c
  call disable_watchdog
  movh.a %a4, hi:0xf00362a8
  lea %a4, [%a4]lo:0xf00362a8
  call disable_watchdog

  // ENDINIT protects BTV, BIV and ISP.
  movh.a %a4, hi:0xf003624c
  lea %a4, [%a4]lo:0xf003624c
  mov %d4, 0
  call set_endinit
  value %d0, __trap_vectors
  mtcr 0xfe24, %d0              // BTV
  value %d0, __interrupt_vectors
  mtcr 0xfe20, %d0              // BIV
  value %d0, __stack_end
  mtcr 0xfe28, %d0              // ISP
  isync
  mov %d4, 1
  call set_endinit

  // Copy .data from the flash and clear .bss.
  address %a4, __data_load
  address %a5, __data_start
  address %a6, __data_end
1:
  jeq.a %a5, %a6, 2f
  ld.w %d0, [%a4+]4
  st.w [%a5+]4, %d0
  j 1b
2:
  address %a5, __bss_start
  address %a6, __bss_end
  mov %d0, 0
3:
  jeq.a %a5, %a6, 4f
  st.w [%a5+]4, %d0
  j 3b
4:
  call main
  // Fall through with the result in %d2.

  .globl _Exit_d2
_Exit_d2:
  disable
  address %a15, exit_table
  and %d2, %d2, 255
  sh %d2, %d2, 3
  addsc.a %a15, %a15, %d2, 0
  ji %a15

  // Set ENDINIT of the watchdog at %a4 to %d4. The password in bits 15:2 reads
  // with bits 7:2 inverted. A locked register needs a password access first.
set_endinit:
  ld.w %d0, [%a4]0
  andn %d1, %d0, 3
  xor %d1, %d1, 0xfc
  jz.t %d0, 1, 1f
  or %d2, %d1, 1
  st.w [%a4]0, %d2
1:
  or %d1, %d1, 2
  or %d1, %d4
  st.w [%a4]0, %d1
2:
  ld.w %d0, [%a4]0
  and %d0, %d0, 1
  jne %d0, %d4, 2b
  ret

disable_watchdog:
  mov %d4, 0
  call set_endinit
  ld.w %d0, [%a4]4              // CON1
  or %d0, %d0, 8                // DR: disable request
  st.w [%a4]4, %d0
  mov %d4, 1
  call set_endinit
  ret

  .macro vector class
  .p2align 5
  mov %d2, 15
  min.u %d2, %d2, %d15
  addi %d2, %d2, 128 + 16 * \class
  j _Exit_d2
  .endm

  .p2align 8
  .globl trap_vectors
trap_vectors:
  vector 0
  vector 1
  vector 2
  vector 3
  vector 4
  vector 5
  vector 6
  vector 7

  .globl exit_table
exit_table:
  .rept 256
  .p2align 3
  wait
  j .-4
  .endr
  .globl startup_end
startup_end:
