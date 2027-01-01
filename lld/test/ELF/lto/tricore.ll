; REQUIRES: tricore
;; Link-time code generation with and without native code.
;; Reference: TC-LD-012.

; RUN: rm -rf %t && split-file %s %t && cd %t
; RUN: llvm-as a.ll -o a.bc
; RUN: opt -module-summary a.ll -o thin.bc
; RUN: llvm-mc -triple=tricore -mcpu=tc162p -filetype=obj b.s -o b.o
; RUN: ld.lld --plugin-opt=mcpu=tc162p a.bc b.o -o a
; RUN: llvm-readelf -h a | FileCheck %s --check-prefix=FLAGS
; RUN: llvm-objdump -d --no-show-raw-insn a | FileCheck %s
; RUN: ld.lld --plugin-opt=mcpu=tc162p thin.bc b.o -o thin
; RUN: llvm-objdump -d --no-show-raw-insn thin | FileCheck %s

; RUN: llvm-objdump -d -j .trapvec --no-show-raw-insn a | FileCheck %s --check-prefix=VECTOR
; RUN: llvm-objdump -d -j .trapvec --no-show-raw-insn thin | FileCheck %s --check-prefix=VECTOR

;; Module-level inline assembly with the code at a vector. Clang records the CPU.
; VECTOR: j {{.*}} <handler>

; FLAGS: Flags: 0x100000
; CHECK:      <_start>:
; CHECK-NEXT: call {{.*}} <callee>
; CHECK-NEXT: add %d2, 0x3
; CHECK-NEXT: ret

;--- a.ll
target datalayout = "e-m:e-p:32:32-i64:32-f64:32-a:0:32-n32-S64"
target triple = "tricore"

module asm(target_cpu: "tc162p")
  ".section .trapvec,\22ax\22,@progbits"
  "j handler"
  ".text"

@llvm.compiler.used = appending global [1 x ptr] [ptr @handler], section "llvm.metadata"

declare i32 @callee(i32)

define void @handler(i32 %tin) #0 {
  ret void
}

define i32 @_start(i32 %x) {
  %r = call i32 @callee(i32 %x)
  %s = add i32 %r, 3
  ret i32 %s
}

attributes #0 = { noinline "interrupt"="trap" }

;--- b.s
.globl callee
callee:
  mov %d2, %d4
  ret
