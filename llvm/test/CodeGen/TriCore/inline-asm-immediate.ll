; RUN: llc -mtriple=tricore -mcpu=tc162p < %s | FileCheck %s
; RUN: not llc -mtriple=tricore -mcpu=tc162p < %S/Inputs/inline-asm-immediate-range.ll 2>&1 \
; RUN:   | FileCheck %s --check-prefix=ERR

; CHECK-LABEL: limits:
; CHECK: # -8 7 -256 255 -32768 32767
; CHECK: # 0 15 511 65535
define void @limits() {
  call void asm sideeffect "# $0 $1 $2 $3 $4 $5", "@3Ks4,@3Ks4,@3Ks9,@3Ks9,@3Ksg,@3Ksg"(i32 -8, i32 7, i32 -256, i32 255, i32 -32768, i32 32767)
  call void asm sideeffect "# $0 $1 $2 $3", "@3Ku4,@3Ku4,@3Ku9,@3Kug"(i32 0, i32 15, i32 511, i32 65535)
  ret void
}

; ERR: error: value out of range for constraint 'Ks4'
