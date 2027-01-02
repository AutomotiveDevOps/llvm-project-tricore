//===-- tricore/udivdi3.c - Implement __udivdi3 ---------------------------===//
//----------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "udivmod64.h"

COMPILER_RT_ABI du_int __udivdi3(du_int a, du_int b) {
  du_int r;
  return divide(a, b, &r);
}
