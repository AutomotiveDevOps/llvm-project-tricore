; RUN: llc -mtriple=tricore -mcpu=tc162p -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=tricore -mcpu=tc162p -O0 -verify-machineinstrs < %s \
; RUN:   | FileCheck %s --check-prefix=O0
; RUN: llc -mtriple=tricore -mcpu=tc162p -filetype=obj < %s \
; RUN:   | llvm-objdump -d --no-show-raw-insn - | FileCheck %s --check-prefix=OBJ

; Requirements: TC-ABI-012, TC-ABI-013.
; An interrupt or trap saves the upper context only. The attribute says who saves
; the lower context. RSLCX and RFE end every handler.

@flag = global i32 0
declare void @work(i32)

define void @vector() "interrupt"="vector" {
; CHECK-LABEL: vector:
; CHECK-NOT:     svlcx
; CHECK:         st.w
; CHECK:         rslcx
; CHECK-NEXT:    rfe
; CHECK-NOT:     ret
  store volatile i32 1, ptr @flag
  ret void
}

; The code at the vector copies the trap identification number to D4.
define void @vector_tin(i32 %tin) "interrupt"="vector" {
; CHECK-LABEL: vector_tin:
; CHECK-NOT:     svlcx
; CHECK-NOT:     %d15
; CHECK:         call work
; CHECK-NEXT:    rslcx
; CHECK-NEXT:    rfe
  call void @work(i32 %tin)
  ret void
}

; Nothing may change a register before SVLCX.
define void @save() "interrupt"="save" {
; CHECK-LABEL: save:
; CHECK:       # %bb.0:
; CHECK-NEXT:    svlcx
; CHECK:         rslcx
; CHECK-NEXT:    rfe
;
; O0-LABEL: save:
; O0:       # %bb.0:
; O0-NEXT:    svlcx
; O0:         rslcx
; O0-NEXT:    rfe
  store volatile i32 1, ptr @flag
  ret void
}

define void @nested() "interrupt"="save" "interrupt-priority"="200" {
; CHECK-LABEL: nested:
; CHECK:       # %bb.0:
; CHECK-NEXT:    bisr 200
; CHECK:         call work
; CHECK-NEXT:    rslcx
; CHECK-NEXT:    rfe
  call void @work(i32 7)
  ret void
}

define void @trap(i32 %tin) "interrupt"="trap" {
; CHECK-LABEL: trap:
; CHECK:       # %bb.0:
; CHECK-NEXT:    svlcx
; CHECK-NEXT:    mov %d4, %d15
; CHECK-NEXT:    call work
; CHECK-NEXT:    rslcx
; CHECK-NEXT:    rfe
;
; OBJ-LABEL: <trap>:
; OBJ-NEXT:    svlcx
; OBJ-NEXT:    mov %d4, %d15
; OBJ-NEXT:    call
; OBJ-NEXT:    rslcx
; OBJ-NEXT:    rfe
  call void @work(i32 %tin)
  ret void
}

define void @trap_unused(i32 %tin) "interrupt"="trap" {
; CHECK-LABEL: trap_unused:
; CHECK:         svlcx
; CHECK-NOT:     mov %d4
; CHECK:         rslcx
  store volatile i32 1, ptr @flag
  ret void
}

; The stack pointer is realigned with D15, which must not lose the TIN.
define void @trap_realigned(i32 %tin) "interrupt"="trap" {
; CHECK-LABEL: trap_realigned:
; CHECK:       # %bb.0:
; CHECK-NEXT:    svlcx
; CHECK-NEXT:    mov %d4, %d15
; CHECK:         insert %d15, %d15
; CHECK:         rslcx
; CHECK-NEXT:    rfe
  %buffer = alloca [64 x i8], align 32
  store volatile i32 %tin, ptr %buffer
  ret void
}

; Every return restores the lower context.
define void @two_returns() "interrupt"="save" {
; CHECK-LABEL: two_returns:
; CHECK:         svlcx
; CHECK-NOT:     ret
; CHECK:         rslcx
; CHECK-NEXT:    rfe
; CHECK-NOT:     {{^[[:space:]]+ret}}
; CHECK-LABEL: normal:
  %value = load volatile i32, ptr @flag
  %zero = icmp eq i32 %value, 0
  br i1 %zero, label %a, label %b
a:
  call void @work(i32 1)
  ret void
b:
  store volatile i32 2, ptr @flag
  ret void
}

define void @normal() {
; CHECK:         ret
; CHECK-NOT:     rfe
  ret void
}
