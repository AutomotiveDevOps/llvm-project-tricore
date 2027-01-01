// Reference: TC-SEL-010, TC-SEL-011, TC-IR-001, TC-IR-004.

// RUN: %clang_cc1 -E -dM -triple tricore-none-eabi -target-cpu tc162p %s | FileCheck %s --check-prefix=COMMON
// RUN: %clang_cc1 -E -dM -triple tricore-none-eabi -target-cpu tc375 %s | FileCheck %s --check-prefixes=COMMON,CHIP
// RUN: %clang_cc1 -E -dM -triple tricore-none-eabi -target-cpu tc37x %s | FileCheck %s --check-prefixes=COMMON,FAMILY

// COMMON-DAG: #define __BIGGEST_ALIGNMENT__ 4
// COMMON-DAG: #define __BYTE_ORDER__ __ORDER_LITTLE_ENDIAN__
// COMMON-DAG: #define __ELF__ 1
// COMMON-DAG: #define __INT32_TYPE__ int
// COMMON-DAG: #define __INT64_TYPE__ long long int
// COMMON-DAG: #define __PTRDIFF_TYPE__ long int
// COMMON-DAG: #define __SIZEOF_DOUBLE__ 8
// COMMON-DAG: #define __SIZEOF_LONG_DOUBLE__ 8
// COMMON-DAG: #define __SIZEOF_POINTER__ 4
// COMMON-DAG: #define __SIZE_TYPE__ long unsigned int
// COMMON-DAG: #define __TC162P__ 1
// COMMON-DAG: #define __TC162__ 1
// COMMON-DAG: #define __TRICORE__ 1
// COMMON-DAG: #define __WCHAR_TYPE__ int
// COMMON-DAG: #define __tricore 1
// COMMON-DAG: #define __tricore__ 1
// CHIP-DAG: #define __TC375__ 1
// FAMILY-DAG: #define __TC37X__ 1

// RUN: %clang_cc1 -E -dM -triple tricore-none-eabi -target-cpu tc375 %s | FileCheck %s --check-prefix=NOT
// RUN: %clang_cc1 -E -dM -triple tricore-none-eabi -target-cpu tc162p %s | FileCheck %s --check-prefix=NOT
// NOT-NOT: #define __CHAR_UNSIGNED__
// NOT-NOT: #define __TC3{{[0-689]}}
// NOT-NOT: #define __TC37X__
