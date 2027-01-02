//===-- tricore/udivmod64.h - 64-bit unsigned division --------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// DVSTEP.U finds 8 bits of a quotient. It is used only with divisors below
// 2^31, because the manual does not say how wide its remainder is.
//
// Plans: 7@plans/20270101_225930_fast-64-bit-division.md
// Reference: TC1.6.2 core architecture manual volume 2, DIV.U and DVSTEP.U.
//
//===----------------------------------------------------------------------===//

#ifndef COMPILER_RT_TRICORE_UDIVMOD64_H
#define COMPILER_RT_TRICORE_UDIVMOD64_H

#include "../int_lib.h"

// Divide n by d. The upper word of n must be less than d, and d less than 2^31.
// The result has the quotient in the lower and the remainder in the upper word.
static __inline udwords divideStep(udwords n, su_int d) {
  __asm__("dvstep.u %A0, %A0, %1\n\t"
          "dvstep.u %A0, %A0, %1\n\t"
          "dvstep.u %A0, %A0, %1\n\t"
          "dvstep.u %A0, %A0, %1"
          : "+d"(n.all)
          : "d"(d));
  return n;
}

// The upper word of (high:low) << n, for n from 0 to 31. This is DEXTR.
static __inline su_int shiftPair(su_int high, su_int low, unsigned n) {
  return __builtin_elementwise_fshl(high, low, n);
}

static __inline du_int divide(du_int n, du_int d, du_int *rem) {
  udwords dividend = {.all = n};
  udwords divisor = {.all = d};
  su_int upper = 0;
  su_int estimate;
  if (divisor.s.high == 0) {
    su_int low = divisor.s.low;
    upper = dividend.s.high / low;
    dividend.s.high %= low;
    if (__builtin_expect((si_int)low >= 0, 1)) {
      udwords result = divideStep(dividend, low);
      *rem = result.s.high;
      result.s.high = upper;
      return result.all;
    }
    // If the upper words are equal after the shift, the quotient of the
    // estimate does not fit.
    udwords half = {.all = dividend.all >> 1};
    estimate = ~(su_int)0;
    if (half.s.high < low >> 1)
      estimate = divideStep(half, low >> 1).s.low;
  } else {
    // Shift the first bit of the divisor to bit 30 of a word. The shift of the
    // dividend is the same, and the lower bits of both are cut off.
    unsigned shift = clzsi(divisor.s.high);
    su_int top = shiftPair(divisor.s.high, divisor.s.low, shift) >> 1;
    udwords half = {.all = n >> 1};
    udwords part;
    part.s.low = shiftPair(half.s.high, half.s.low, shift);
    part.s.high = shiftPair(0, half.s.high, shift);
    estimate = divideStep(part, top).s.low;
  }

  // The estimate is not too small. The product and the remainder have 96 bits,
  // and the remainder is negative if the estimate is too large.
  udwords low = {.all = (du_int)estimate * divisor.s.low};
  udwords high = {.all = (du_int)estimate * divisor.s.high + low.s.high};
  udwords product = {.s = {low.s.low, high.s.low}};
  du_int r = dividend.all - product.all;
  si_int sign = -(si_int)high.s.high - (dividend.all < product.all);
  while (__builtin_expect(sign < 0, 0)) {
    --estimate;
    r += d;
    sign += r < d;
  }
  *rem = r;
  udwords q = {.s = {estimate, upper}};
  return q.all;
}

#endif // COMPILER_RT_TRICORE_UDIVMOD64_H
