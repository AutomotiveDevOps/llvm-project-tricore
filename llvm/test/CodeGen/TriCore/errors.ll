; RUN: split-file %s %t
; RUN: not llc -mtriple=tricore < %t/plain.ll 2>&1 | FileCheck %s --check-prefix=CPU
; RUN: not llc -mtriple=tricore -mcpu=tc162p < %t/convention.ll 2>&1 | FileCheck %s --check-prefix=CC
; RUN: not llc -mtriple=tricore -mcpu=tc162p < %t/thread.ll 2>&1 | FileCheck %s --check-prefix=TLS
; RUN: not llc -mtriple=tricore -mcpu=tc162p < %t/musttail.ll 2>&1 | FileCheck %s --check-prefix=TAIL
; RUN: not llc -mtriple=tricore -mcpu=tc162p < %t/caller.ll 2>&1 | FileCheck %s --check-prefix=CALLER
; RUN: llc -mtriple=tricore -mcpu=tc375 < %t/plain.ll | FileCheck %s --check-prefix=CHIP

; CPU: LLVM ERROR: no TriCore CPU selected; use -mcpu
; CC: LLVM ERROR: unsupported calling convention
; TLS: error: {{.*}}thread-local variables are not supported
; TAIL: LLVM ERROR: musttail calls are not supported on TriCore
; CALLER: error: {{.*}}only the current frame address is available
; CHIP-LABEL: f:
; CHIP: ret

;--- plain.ll
define void @f() {
  ret void
}

;--- convention.ll
define ghccc void @f() {
  ret void
}

;--- thread.ll
@t = thread_local global i32 0
define i32 @f() {
  %r = load i32, ptr @t
  ret i32 %r
}

;--- musttail.ll
declare void @g()
define void @f() {
  musttail call void @g()
  ret void
}

;--- caller.ll
define ptr @f() {
  %r = call ptr @llvm.frameaddress.p0(i32 1)
  ret ptr %r
}
