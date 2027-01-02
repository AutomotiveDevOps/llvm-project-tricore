// REQUIRES: tricore-registered-target
// RUN: %clang_cc1 -triple tricore-none-eabi -target-cpu tc375 -emit-llvm -O1 %s -o - | FileCheck %s
// RUN: %clang_cc1 -triple tricore-none-eabi -target-cpu tc375 -fno-aapcs-bitfield-width -emit-llvm -O1 %s -o - | FileCheck %s --check-prefix=NARROW
// RUN: %clang_cc1 -triple tricore-none-eabi -target-cpu tc375 -S -O1 %s -o - | FileCheck %s --check-prefix=ASM

// A volatile bit-field is accessed with the width of its type.
// Reference: plans/20270101_214109_tricore-firmware-fixes.md; TC-IR-006.

typedef struct { unsigned low : 16; unsigned mid : 8; unsigned high : 8; } reg;
typedef union { unsigned word; reg bits; } aligned_reg;
struct mixed { unsigned char byte; unsigned a : 8; unsigned b : 16; };
struct small { unsigned short a : 3; unsigned short b : 13; };

// CHECK-LABEL: @read(
// CHECK: load volatile i32, ptr %p, align 2
// NARROW-LABEL: @read(
// NARROW-NOT: load volatile i32
// ASM-LABEL: read:
// ASM: ld.w
// ASM-NOT: ld.
// ASM: ret
unsigned read(volatile reg *p) { return p->high; }

// CHECK-LABEL: @write(
// CHECK: load volatile i32, ptr %p, align 2
// CHECK: store volatile i32 %{{.*}}, ptr %p, align 2
// ASM-LABEL: write:
// ASM: ld.w
// ASM: st.w
// ASM-NOT: st.
// ASM: ret
void write(volatile reg *p) { p->mid = 5; }

// CHECK-LABEL: @read_union(
// CHECK: load volatile i32, ptr %p, align 4
unsigned read_union(volatile aligned_reg *p) { return p->bits.high; }

// Another access is not wider than necessary.
// CHECK-LABEL: @plain(
// CHECK-NOT: load i32
// CHECK: ret
unsigned plain(reg *p) { return p->high; }

// The word holds a member that is no bit-field.
// CHECK-LABEL: @shared(
// CHECK-NOT: load volatile i32
// CHECK: ret
unsigned shared(volatile struct mixed *p) { return p->b; }

// CHECK-LABEL: @halfword(
// CHECK: load volatile i16
unsigned halfword(volatile struct small *p) { return p->b; }
