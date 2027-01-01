; RUN: llc -mtriple=tricore -mcpu=tc162p -verify-machineinstrs < %s | FileCheck %s
; RUN: llc -mtriple=tricore -mcpu=tc162p -filetype=obj < %s \
; RUN:   | llvm-objdump -d - | FileCheck %s --check-prefix=OBJ

; The system intrinsics select one instruction and stay in order.
; Reference: TC-EXT-007, TC-EXT-008.

@shared = global i32 0

; CHECK-LABEL: core_registers:
; CHECK: mfcr %d[[R:[0-9]+]], 65068
; CHECK: mtcr 65068, %d{{[0-9]+}}
; CHECK: isync
define i32 @core_registers(i32 %v) {
  %old = call i32 @llvm.tricore.mfcr(i32 65068)
  call void @llvm.tricore.mtcr(i32 65068, i32 %v)
  call void @llvm.tricore.isync()
  ret i32 %old
}

; The store stays inside the critical section.
; CHECK-LABEL: critical:
; CHECK: disable %d[[S:[0-9]+]]
; CHECK: st.w
; CHECK: dsync
; CHECK: restore %d[[S]]
define void @critical(i32 %v) {
  %state = call i32 @llvm.tricore.disable()
  store i32 %v, ptr @shared
  call void @llvm.tricore.dsync()
  call void @llvm.tricore.restore(i32 %state)
  ret void
}

; CHECK-LABEL: simple:
; CHECK: enable
; CHECK: wait
; CHECK: nop
; CHECK: debug
define void @simple() {
  call void @llvm.tricore.enable()
  call void @llvm.tricore.wait()
  call void @llvm.tricore.nop()
  call void @llvm.tricore.debug()
  ret void
}

; The value is live across the trap, so it is not in the lower context.
; CHECK-LABEL: trap:
; CHECK: mov %d[[K:8|9|1[0-5]]], %d4
; CHECK: syscall 255
; CHECK: %d2, %d[[K]]
; OBJ-LABEL: <trap>:
; OBJ: ad f0 8f 00 syscall 0xff
define i32 @trap(i32 %v) {
  call void @llvm.tricore.syscall(i32 255)
  ret i32 %v
}

; CHECK-LABEL: crc:
; CHECK: crc32.b %d{{[0-9]+}}, %d4, %d5
; CHECK: crc32b.w
; CHECK: crc32l.w
; CHECK: parity
define i32 @crc(i32 %crc, i32 %data) {
  %a = call i32 @llvm.tricore.crc32.b(i32 %crc, i32 %data)
  %b = call i32 @llvm.tricore.crc32b.w(i32 %a, i32 %data)
  %c = call i32 @llvm.tricore.crc32l.w(i32 %b, i32 %data)
  %d = call i32 @llvm.tricore.parity(i32 %c)
  ret i32 %d
}
