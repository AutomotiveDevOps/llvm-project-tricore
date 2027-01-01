// RUN: %clang_cc1 -triple tricore-none-eabi -target-cpu tc375 -O1 -emit-llvm %s -o - | FileCheck %s
// Reference: TC-EXT-007, TC-EXT-008.

// CHECK-LABEL: @core(
// CHECK: call i32 @llvm.tricore.mfcr(i32 65068)
// CHECK: call void @llvm.tricore.mtcr(i32 65068, i32 %{{.*}})
// CHECK: call void @llvm.tricore.isync()
// CHECK: call void @llvm.tricore.dsync()
unsigned core(unsigned v) {
  unsigned old = __builtin_tricore_mfcr(0xfe2c);
  __builtin_tricore_mtcr(0xfe2c, v);
  __builtin_tricore_isync();
  __builtin_tricore_dsync();
  return old;
}

// CHECK-LABEL: @interrupts(
// CHECK: [[S:%.*]] = {{.*}}call i32 @llvm.tricore.disable()
// CHECK: call void @llvm.tricore.restore(i32 [[S]])
// CHECK: call void @llvm.tricore.enable()
// CHECK: call void @llvm.tricore.wait()
// CHECK: call void @llvm.tricore.nop()
// CHECK: call void @llvm.tricore.debug()
// CHECK: call void @llvm.tricore.syscall(i32 7)
void interrupts(void) {
  unsigned state = __builtin_tricore_disable();
  __builtin_tricore_restore(state);
  __builtin_tricore_enable();
  __builtin_tricore_wait();
  __builtin_tricore_nop();
  __builtin_tricore_debug();
  __builtin_tricore_syscall(7);
}

// CHECK-LABEL: @data(
// CHECK: call i32 @llvm.tricore.crc32.b(
// CHECK: call i32 @llvm.tricore.crc32b.w(
// CHECK: call i32 @llvm.tricore.crc32l.w(
// CHECK: call i32 @llvm.tricore.parity(
unsigned data(unsigned crc, unsigned x) {
  crc = __builtin_tricore_crc32_b(crc, x);
  crc = __builtin_tricore_crc32b_w(crc, x);
  crc = __builtin_tricore_crc32l_w(crc, x);
  return __builtin_tricore_parity(crc);
}
