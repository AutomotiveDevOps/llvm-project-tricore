; RUN: llc -mtriple=tricore -mcpu=tc162p -verify-machineinstrs < %s | FileCheck %s

; 64-bit operands of inline assembly are pairs of data registers.
; Reference: plans/20270101_215747_inline-asm-pairs-and-core-registers.md, "Operands"; TC-IR-008.

; CHECK-LABEL: modifiers:
; CHECK: # r=%e2 %d2 %d3 %d2 a=%e4 %d4 %d5 %d4
define i64 @modifiers(i64 %a) {
  %r = call i64 asm "# r=${0:A} ${0:L} ${0:H} $0 a=${1:A} ${1:L} ${1:H} $1", "=d,d"(i64 %a)
  ret i64 %r
}

; CHECK-LABEL: tied:
; CHECK: # %e[[#R:]]
define i64 @tied(i64 %a) {
  %r = call i64 asm "# ${0:A}", "=d,0"(i64 %a)
  ret i64 %r
}

; The result is not in a register of an input.
; CHECK-LABEL: early:
; CHECK: # %e{{2|0}} %e4 %d6
define i64 @early(i64 %a, i32 %b) {
  %r = call i64 asm "# ${0:A} ${1:A} $2", "=&d,d,d"(i64 %a, i32 %b)
  ret i64 %r
}

; CHECK-LABEL: real:
; CHECK: # %e{{[0-9]+}}
define double @real(double %a) {
  %r = call double asm "# ${0:A}", "=r,0"(double %a)
  ret double %r
}

; CHECK-LABEL: vector:
; CHECK: # %e4
define void @vector(<2 x i32> %a) {
  call void asm sideeffect "# ${0:A}", "d"(<2 x i32> %a)
  ret void
}

; The name of the lower register, or of the pair.
; CHECK-LABEL: bound:
; CHECK: mov %e6, %d5, %d4
; CHECK: # %e8 %e6
; CHECK: # %e6 %e8
; CHECK-NEXT: #NO_APP
; CHECK-NEXT: mov %e2, %d7, %d6
define i64 @bound(i64 %a) {
  %r = call i64 asm "# ${0:A} ${1:A}", "={d8},{e6}"(i64 %a)
  %s = call i64 asm "# ${0:A} ${1:A}", "={e6},{d8}"(i64 %r)
  ret i64 %s
}

; CHECK-LABEL: two_results:
; CHECK: # %e{{[0-9]+}} %d{{[0-9]+}} %e{{[0-9]+}}
define i64 @two_results(i64 %a) {
  %r = call { i64, i32, i64 } asm "# ${0:A} $1 ${2:A}", "=d,=d,=d"()
  %x = extractvalue { i64, i32, i64 } %r, 0
  %y = extractvalue { i64, i32, i64 } %r, 2
  %s = add i64 %x, %y
  ret i64 %s
}

; CHECK-LABEL: immediate:
; CHECK: # -5 -5 -1
; CHECK: # 878082192 18
define void @immediate() {
  call void asm sideeffect "# $0 ${0:L} ${0:H}", "i"(i32 -5)
  call void asm sideeffect "# ${0:L} ${0:H}", "i"(i64 78187493520)
  ret void
}

; A pair is saved while a call changes its registers.
; CHECK-LABEL: across_call:
; CHECK: call f
; CHECK: # %e{{[0-9]+}}
define void @across_call(i64 %a) {
  %r = call i64 asm "# ${0:A}", "=d,~{d8},~{d9},~{d10},~{d11},~{d12},~{d13},~{d14},~{d15}"()
  call void @f()
  call void asm sideeffect "# ${0:A}", "d"(i64 %r)
  ret void
}
declare void @f()

; A clobber of a pair changes both registers.
; CHECK-LABEL: clobber:
; CHECK-DAG: mov %d2, %d5
; CHECK-DAG: mov.aa %a[[#P:]], %a5
; CHECK: # clobber
; CHECK: st.w [%a[[#P]]], %d2
define i32 @clobber(i32 %x, i32 %a, ptr %q, ptr %p) {
  call void asm sideeffect "# clobber", "~{e4},~{p4}"()
  store i32 %a, ptr %p
  ret i32 %a
}
