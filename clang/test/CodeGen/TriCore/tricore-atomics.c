// RUN: %clang_cc1 -triple tricore-none-eabi -target-cpu tc375 -O1 -emit-llvm %s -o - | FileCheck %s
// Up to 4 bytes are lock-free. Reference: TC-EXT-010, TC-EXT-012.

_Static_assert(__atomic_always_lock_free(1, 0), "");
_Static_assert(__atomic_always_lock_free(2, 0), "");
_Static_assert(__atomic_always_lock_free(4, 0), "");
_Static_assert(!__atomic_always_lock_free(8, 0), "");
_Static_assert(__CLANG_ATOMIC_CHAR_LOCK_FREE == 2, "");
_Static_assert(__CLANG_ATOMIC_POINTER_LOCK_FREE == 2, "");
_Static_assert(__CLANG_ATOMIC_LLONG_LOCK_FREE == 1, "");
_Static_assert(__GCC_HAVE_SYNC_COMPARE_AND_SWAP_1 && __GCC_HAVE_SYNC_COMPARE_AND_SWAP_2 &&
               __GCC_HAVE_SYNC_COMPARE_AND_SWAP_4, "");
#ifdef __GCC_HAVE_SYNC_COMPARE_AND_SWAP_8
#error "not lock-free"
#endif

// CHECK-LABEL: @add(
// CHECK: atomicrmw add ptr %p, i16 %v seq_cst, align 2
short add(_Atomic short *p, short v) { return __c11_atomic_fetch_add(p, v, __ATOMIC_SEQ_CST); }

// CHECK-LABEL: @swap(
// CHECK: cmpxchg ptr %p, i32 %{{.*}}, i32 %n acquire monotonic, align 4
_Bool swap(int *p, int e, int n) {
  return __atomic_compare_exchange_n(p, &e, n, 0, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED);
}

// CHECK-LABEL: @wide(
// CHECK: load atomic i64, ptr %p monotonic, align 4
long long wide(_Atomic long long *p) { return __c11_atomic_load(p, __ATOMIC_RELAXED); }

// CHECK-LABEL: @bits(
// CHECK: call void @llvm.tricore.ldmst(ptr %p, i32 %v, i32 255)
// CHECK: call i32 @llvm.tricore.swapmsk.w(ptr %p, i32 %v, i32 1)
unsigned bits(volatile unsigned *p, unsigned v) {
  __builtin_tricore_ldmst(p, v, 255);
  return __builtin_tricore_swapmsk_w(p, v, 1);
}
