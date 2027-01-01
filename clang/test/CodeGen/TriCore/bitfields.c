// RUN: %clang_cc1 -triple tricore-none-eabi -target-cpu tc375 -funsigned-bitfields -emit-llvm -O1 %s -o - | FileCheck %s --check-prefixes=CHECK,UNSIGNED
// RUN: %clang_cc1 -triple tricore-none-eabi -target-cpu tc375 -emit-llvm -O1 %s -o - | FileCheck %s --check-prefixes=CHECK,SIGNED

// A field may cross one 16-bit boundary. Another one starts at the next
// halfword.
struct cross { char a; int b : 17; };
struct pad { char a; int b : 25; };
// CHECK-DAG: @cross = {{.*}} { i8 0, i8 -1, i8 -1, i8 1 }
// CHECK-DAG: @pad = {{.*}} { i8 0, {{.*}}i8 -1, i8 -1, i8 -1, i8 1
struct cross cross = {0, -1};
struct pad pad = {0, -1};

typedef int word;
struct fields {
  int plain : 4;
  signed int written : 4;
  word name : 4;
  const long qualified : 4;
};

// A plain integer type is unsigned.
// CHECK-LABEL: @plain(
// UNSIGNED: and i16 %{{.*}}, 15
// SIGNED: ashr
int plain(struct fields *p) { return p->plain; }

// UNSIGNED-LABEL: @qualified(
// UNSIGNED-NOT: ashr
// UNSIGNED: ret i32
int qualified(struct fields *p) { return p->qualified; }

// A written sign and a typedef name keep the type.
// CHECK-LABEL: @written(
// CHECK: ashr
int written(struct fields *p) { return p->written; }

// CHECK-LABEL: @name(
// CHECK: ashr
int name(struct fields *p) { return p->name; }
