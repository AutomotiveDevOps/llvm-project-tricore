/// The TriCore bare-metal toolchain.
/// Reference: TC-NAME-001, TC-NAME-002, TC-SEL-014, TC-IR-009, TC-LD-001.

/// Every accepted spelling is the same target.
// RUN: %clang -### --target=tricore-unknown-none-eabi -mcpu=tc375 --sysroot= -c %s 2>&1 | FileCheck %s --check-prefix=CC1
// RUN: %clang -### --target=tricore-none-eabi -mcpu=tc375 --sysroot= -c %s 2>&1 | FileCheck %s --check-prefix=CC1
// RUN: %clang -### --target=tricore-elf -mcpu=tc375 --sysroot= -c %s 2>&1 | FileCheck %s --check-prefix=CC1
// RUN: %clang -### --target=tricore-none-elf -mcpu=tc375 --sysroot= -c %s 2>&1 | FileCheck %s --check-prefix=CC1
// CC1: "-cc1" "-triple" "tricore-unknown-{{(none|unknown)}}-{{(eabi|elf)}}"
// CC1-SAME: "-nostdsysteminc"
// CC1-SAME: "-target-cpu" "tc375"
// CC1-SAME: "-target-abi" "eabi"
// CC1-SAME: "-fshort-enums"
// CC1-SAME: "-funsigned-bitfields"
// CC1-NOT: "-fno-signed-char"

/// No header or library of the host is used.
// RUN: rm -rf %t && mkdir -p %t
// RUN: %clang -### --target=tricore-none-eabi -mcpu=tc375 --sysroot=%t %s 2>&1 | FileCheck %s --check-prefix=LINK -DSYSROOT=%t
// LINK-NOT: "/usr
// LINK: "-internal-isystem" "[[SYSROOT]]{{[/\\]+}}include"
// LINK-NOT: "/usr
// LINK: ld.lld{{(.exe)?}}"
// LINK-SAME: "--sysroot=[[SYSROOT]]" "-Bstatic" "-m" "elf32tricore"
// LINK-SAME: libclang_rt.builtins
// LINK-SAME: "-lc"
// LINK-NOT: "-T
// LINK-NOT: "/usr

/// The chip does not choose a linker script or any other file.
// RUN: %clang -### --target=tricore-none-eabi -mcpu=tc375 --sysroot= -nostdlib %s 2>&1 | FileCheck %s --check-prefix=NOSTDLIB
// NOSTDLIB: "-Bstatic" "-m" "elf32tricore" {{("-L[^"]*" )*}}"{{[^"]*}}.o" "-o" "a.out"

/// Link-time code generation gets the CPU.
// RUN: %clang -### --target=tricore-none-eabi -mcpu=tc375 --sysroot= -flto -nostdlib %s 2>&1 | FileCheck %s --check-prefix=LTO
// LTO: "-plugin-opt=mcpu=tc375"

/// The EABI defines no exception handling.
// RUN: %clang -### --target=tricore-none-eabi -mcpu=tc375 --sysroot= -x c++ -c %s 2>&1 | FileCheck %s --check-prefix=CXX
// CXX-NOT: "-fcxx-exceptions"

// RUN: %clang -### --target=tricore-none-eabi -mcpu=tc375 --sysroot= -fsigned-bitfields -fno-short-enums -c %s 2>&1 | FileCheck %s --check-prefix=GNU
// GNU-NOT: "-fshort-enums"
// GNU-NOT: "-funsigned-bitfields"
