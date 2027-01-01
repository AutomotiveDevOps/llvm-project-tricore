#!/usr/bin/env python3
# ===----------------------------------------------------------------------===##
#
# Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
# See https://llvm.org/LICENSE.txt for license information.
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# ===----------------------------------------------------------------------===##
"""Generate a random C program with single-precision arithmetic.

The program defines `unsigned test(unsigned x, unsigned y, unsigned long long z)`.
On TriCore it uses the operators of C. On the host it uses a model of the FPU:
arithmetic takes denormal operands as zero and gives zero for denormal results
(volume 2 of the TC1.6.2 core architecture manual, 3.2). Standard optimizations
can change results for denormal values, so the host program sets `den` if a
denormal value took part. Do not compare these results.

Reference: plans/20270101_020043_tricore-llvm-backend.md, "Execution tests";
TC-QA-007.
"""

import random
import sys

CONSTANTS = ["0.0f", "-0.0f", "1.0f", "-1.0f", "0.5f", "3.25f", "2e-38f"]
CONSTANTS += ["1e38f", "1e-20f", "-7.0f", "16777216.0f"]
COMPARISONS = ["<", "<=", ">", ">=", "==", "!="]
CLASSES = ["isnan", "isinf", "isfinite", "isnormal", "signbit"]
VARIABLES = 6

PROLOGUE = """typedef unsigned u32; typedef unsigned long long u64;
static inline u32 bits(float f) {
  u32 u;
  __builtin_memcpy(&u, &f, 4);
  return f != f ? 0x7fc00000u : u;
}
static inline float flt(u32 u) { float f; __builtin_memcpy(&f, &u, 4); return f; }
#ifdef __tricore__
#define D(x) ((double)(x))
#define N(x) ((float)(x))
#define ADD(a, b) ((a) + (b))
#define SUB(a, b) ((a) - (b))
#define MUL(a, b) ((a) * (b))
#define DIV(a, b) ((a) / (b))
#define FMA(a, b, c) __builtin_fmaf(a, b, c)
#else
int den;
static float dz(float x) {
  if (x == 0 || x != x || __builtin_fabsf(x) >= 0x1p-126f) return x;
  den = 1;
  return __builtin_copysignf(0, x);
}
/* A sum, product or quotient of floats rounds correctly through double. */
static float fin(double r) {
  if (r != r) return __builtin_nanf("");
  if (r == 0 || __builtin_fabs(r) >= 0x1p-126) return (float)r;
  den = 1;
  return (float)__builtin_copysign(0, r);
}
static double D(float x) { dz(x); return x; }
static float N(double x) { dz((float)x); return (float)x; }
static float ADD(float a, float b) { return fin((double)dz(a) + dz(b)); }
static float SUB(float a, float b) { return fin((double)dz(a) - dz(b)); }
static float MUL(float a, float b) { return fin((double)dz(a) * dz(b)); }
static float DIV(float a, float b) { return fin((double)dz(a) / dz(b)); }
static float FMA(float a, float b, float c) {
  a = dz(a); b = dz(b); c = dz(c);
  float f = fin(__builtin_fma(a, b, c));
  return f != f || f == 0 ? f : __builtin_fmaf(a, b, c);
}
#endif
/* LLVM does not define the sign of a NaN that arithmetic gives. Clear it. */
#define SIGN(x) flt(bits(x))
#define F2I(x) ({ float t_ = (x); t_ > -2e9f && t_ < 2e9f ? (int)t_ : 7; })
#define F2U(x) ({ float t_ = (x); t_ > -1.0f && t_ < 4e9f ? (u32)t_ : 9u; })
"""


class Generator:
    def __init__(self, seed):
        self.r = random.Random(seed)

    def variable(self):
        return f"f{self.r.randrange(VARIABLES)}"

    def real(self, depth):
        r = self.r
        if depth <= 0 or r.random() < 0.12:
            return r.choice(
                [self.variable()] * 4
                + [f"a[{r.randrange(8)}]", f"a[(u>>{r.randrange(28)})&7]"]
                + [r.choice(CONSTANTS)]
            )
        a = self.real(depth - 1)
        kind = r.randrange(20)
        if kind < 11:
            name = r.choice(["ADD", "SUB", "MUL", "MUL", "DIV"])
            return f"{name}({a},{self.real(depth - 1)})"
        if kind in (11, 19):
            sign = "-" if kind == 19 else ""
            return f"FMA({sign}({a}),{self.real(depth - 1)},{self.real(depth - 1)})"
        if kind == 12:
            return f"(-({a}))"
        if kind == 13:
            return f"__builtin_fabsf({a})"
        if kind == 14:
            return f"__builtin_copysignf({a},SIGN({self.real(depth - 1)}))"
        if kind == 15:
            return f"({self.condition(depth - 1)}?{a}:{self.real(depth - 1)})"
        if kind == 16:
            return f"(float)({self.integer(depth - 1)})"
        if kind == 17:
            return f"(float)(int)({self.integer(depth - 1)})"
        return f"N(D({a})*{r.choice(['0.1', '3.0', '1e-3'])})"

    def condition(self, depth):
        r = self.r
        kind = r.randrange(9)
        if kind < 6:
            a, b = self.real(depth - 1), self.real(depth - 1)
            return f"{a}{r.choice(COMPARISONS)}{b}"
        if kind == 6:
            a, b = self.real(depth - 1), self.real(depth - 1)
            return f"!({a}{r.choice(COMPARISONS[:4])}{b})"
        if kind == 7:
            name = r.choice(CLASSES)
            a = self.real(depth - 1)
            return f"!!__builtin_{name}({f'SIGN({a})' if name == 'signbit' else a})"
        if depth <= 0:
            return f"u&{1 << r.randrange(9)}"
        a, b = self.condition(depth - 1), self.condition(depth - 1)
        return f"(({a}){r.choice(['&&', '||'])}({b}))"

    def integer(self, depth):
        kind = self.r.randrange(6)
        if kind == 2:
            return f"(u32)F2I({self.real(depth - 1)})"
        if kind == 3:
            return f"F2U({self.real(depth - 1)})"
        if kind == 4:
            return f"(u32)({self.condition(depth - 1)})"
        return {0: "u", 1: "v", 5: "(u^v)"}[kind]

    def statement(self, depth):
        r = self.r
        kind = r.randrange(9)
        if kind < 4:
            return f"{self.variable()}={self.real(3)};"
        if kind == 4:
            return f"a[{r.randrange(8)}]={self.real(2)};"
        if kind == 5:
            return f"u=u*33+{self.integer(2)};"
        if kind == 6:
            if depth <= 0:
                return f"v^=bits({self.real(2)});"
            then, other = self.statement(depth - 1), self.statement(depth - 1)
            return f"if({self.condition(2)}) {{ {then} }} else {{ {other} }}"
        if kind == 7:
            if depth <= 1:
                return f"v+={self.integer(1)};"
            return (
                f"for(i=0;i<{r.randrange(2, 9)};i++) {{"
                f" {self.variable()}={self.real(2)}; a[i&7]={self.real(1)}; }}"
            )
        return f"{self.variable()}=g({self.variable()},{self.real(1)});"

    def program(self):
        names = [f"f{i}" for i in range(VARIABLES)]
        out = [PROLOGUE]
        out.append("__attribute__((noinline)) static float g(float f0, float f1) {")
        out.append("  float f2=f1,f3=f0,f4=f0,f5=f1,a[8]={1,2,3,4,5,6,7,8};")
        out.append(f"  u32 u=bits(f0),v=3; return {self.real(3)};")
        out.append("}")
        out.append("u32 test(u32 u, u32 v, u64 w) {")
        out.append("  int i; float f0=flt(u),f1=flt(v),f2=flt((u32)w),a[8];")
        out.append("  float f3=flt((u32)(w>>32)),f4=(float)(int)u;")
        out.append("  float f5=(float)(v>>20)*0x1p-4f;")
        out.append("  for(i=0;i<8;i++) a[i]=flt((u>>i)*2654435761u);")
        for _ in range(self.r.randrange(4, 10)):
            out.append("  " + self.statement(2))
        out.append("  u32 h=u^v;")
        out.append("  " + " ".join(f"h=h*31+bits({n});" for n in names))
        out.append("  for(i=0;i<8;i++) h=h*31+bits(a[i]);")
        out.append("  return h;")
        out.append("}")
        return "\n".join(out) + "\n"


def generate(seed):
    return Generator(seed).program()


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit("usage: gen_float_program.py seed")
    sys.stdout.write(generate(int(sys.argv[1])))
