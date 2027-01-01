//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Startup code for test programs on the tricore_testboard machine of QEMU. It
// is not for real devices: it sets up no clocks, watchdogs or memory protection.
//
// The exit code of QEMU is the result of main(), or 128 + 16 * class + TIN after
// a trap (a TIN above 15 gives 15). See volume 1 of the TC1.6.2 core
// architecture manual, chapter 4 for the context save areas and chapter 6 for
// the trap vectors.
//
//===----------------------------------------------------------------------===//

  .section .text.start,"ax",@progbits
  .globl _start
_start:
  // Supervisor mode, interrupt stack, write access to the global registers, no
  // call depth counting.
  mov %d0, 0xb7f
  mtcr 0xfe04, %d0              // PSW
  isync
  movh.a %a10, hi:__stack_end
  lea %a10, [%a10]lo:__stack_end
  movh %d0, hi:trap_vectors
  addi %d0, %d0, lo:trap_vectors
  mtcr 0xfe24, %d0              // BTV
  mov %d0, 0
  mtcr 0xfe00, %d0              // PCXI
  isync

  // Link the context save areas. %d1 is the link to the area at %a15.
  movh.a %a15, hi:__csa_start
  lea %a15, [%a15]lo:__csa_start
  movh %d2, hi:__csa_end
  addi %d2, %d2, lo:__csa_end
  mov %d3, 0                    // the last link
  mov.d %d0, %a15
1:
  // Segment to bits 19:16, offset bits 21:6 to bits 15:0.
  extr.u %d1, %d0, 28, 4
  sh %d1, %d1, 16
  extr.u %d4, %d0, 6, 16
  or %d1, %d4
  st.w [%a15]0, %d3
  mov %d3, %d1
  addi %d0, %d0, 64
  lea %a15, [%a15]64
  jlt.u %d0, %d2, 1b
  mtcr 0xfe38, %d3              // FCX: the newest area is the head
  // The last three areas are left for the trap handler.
  movh %d0, hi:__csa_start+128
  addi %d0, %d0, lo:__csa_start+128
  extr.u %d1, %d0, 28, 4
  sh %d1, %d1, 16
  extr.u %d4, %d0, 6, 16
  or %d1, %d4
  mtcr 0xfe3c, %d1              // LCX
  isync

  // Clear .bss.
  movh.a %a15, hi:__bss_start
  lea %a15, [%a15]lo:__bss_start
  movh.a %a2, hi:__bss_end
  lea %a2, [%a2]lo:__bss_end
  mov %d0, 0
2:
  jeq.a %a15, %a2, 3f
  st.w [%a15+]4, %d0
  j 2b
3:
  call main
  // Fall through with the result in %d2.

  .globl _Exit_d2
_Exit_d2:
  movh.a %a15, 0xf000
  st.w [%a15]0, %d2
4:
  j 4b

  .macro vector class
  .p2align 5
  mov %d2, 15
  min.u %d2, %d2, %d15
  addi %d2, %d2, 128 + 16 * \class
  j _Exit_d2
  .endm

  .p2align 8
trap_vectors:
  vector 0
  vector 1
  vector 2
  vector 3
  vector 4
  vector 5
  vector 6
  vector 7
