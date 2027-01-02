#!/usr/bin/env python3
# ===----------------------------------------------------------------------===##
#
# Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
# See https://llvm.org/LICENSE.txt for license information.
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# ===----------------------------------------------------------------------===##
"""Generate a random C program with defined behavior.

The program defines `unsigned test(unsigned x, unsigned y, unsigned long long z)`.
The same seed always gives the same program. Compile it with -fwrapv and
-fno-strict-aliasing. It does not depend on the sizes of long and pointers.

Reference: plans/20270101_020043_tricore-llvm-backend.md, "Execution tests";
TC-QA-007.
"""

import random
import sys

INT_TYPES = ["int", "u", "short", "signed char", "unsigned char"]
INT_TYPES += ["unsigned short", "L", "U"]
ARG_TYPES = INT_TYPES + ["u*", "struct s2", "struct s5", "double", "u*"]
RETURN_TYPES = ["u", "U", "struct s2", "struct s5", "double", "short"]
COMPARISONS = ["<", ">", "<=", ">=", "==", "!="]
CALLS = [
    "__builtin_popcount((u)%s)",
    "__builtin_bswap32((u)%s)",
    "__builtin_clz((u)%s|1)",
    "__builtin_ctzll((U)%s|(1ull<<40))",
    "(u)(L)(double)(int)%s",
    "(u)(int)((float)(short)%s*2.5f)",
    "ga[(u)%s&15]",
    "gs[(u)%s&15]",
    "gc[(u)%s&15]",
    "gl[(u)%s&3]",
]

# How to use a value of a type that is not an integer in an expression.
ARG_VALUES = {
    "u*": ["{0}[1]"],
    "struct s2": ["{0}.a", "{0}.b", "{0}.c"],
    "struct s5": ["{0}.v[2]", "{0}.w"],
    "double": ["(u)(int){0}"],
}

PROLOGUE = r"""
typedef unsigned u; typedef unsigned long long U; typedef long long L;
struct s2 { short a; signed char b; u c; };
struct s5 { u v[5]; U w; };
static u cs = 1;
static void mix(U x) {
  cs = (cs ^ (u)x ^ (u)(x >> 32)) * 16777619u;
  cs = cs << 7 | cs >> 25;
}
u ga[16]; short gs[16]; signed char gc[16];
U gl[4] = {1, 2, 3, 0x123456789abcdefull};
static const char str[] = "tricore\n\"x";
static u va(int n, ...) {
  __builtin_va_list a, b;
  __builtin_va_start(a, n);
  __builtin_va_copy(b, a);
  u r = 0;
  for (int i = 0; i < n; i++)
    r = r * 31 + __builtin_va_arg(a, u);
  r ^= __builtin_va_arg(b, u);
  __builtin_va_end(b);
  __builtin_va_end(a);
  return r;
}
static __attribute__((noinline)) int cmp(u a, u b) {
  return a < b ? -1 : a > b;
}
static __attribute__((noinline)) int rcmp(u a, u b) { return cmp(b, a); }
static __attribute__((noinline)) void sort(u *p, int n, int (*c)(u, u)) {
  for (int i = 1; i < n; i++)
    for (int j = i; j && c(p[j], p[j - 1]) < 0; j--) {
      u t = p[j];
      p[j] = p[j - 1];
      p[j - 1] = t;
    }
}
static __attribute__((noinline)) u fib(u n) {
  return n < 2 ? n : fib(n - 1) + fib(n - 2);
}
"""


class Generator:
    def __init__(self, seed, words=45000):
        self.r = random.Random(seed)
        self.functions = []  # (name, argument types, return type)
        # Words for large arrays. A TC375 has 240 KB for data, contexts and stack.
        self.words = words

    def leaf(self, names):
        r = self.r
        if r.random() < 0.75:
            return r.choice(names)
        kind = r.randrange(3)
        if kind == 0:
            return "%du" % r.getrandbits(r.choice([3, 8, 9, 16, 31, 32]))
        if kind == 1:
            return "(-%d)" % r.getrandbits(r.choice([3, 8, 15, 20]))
        return "0x%xull" % r.getrandbits(64)

    def expr(self, names, depth):
        r = self.r
        if depth <= 0 or r.random() < 0.12:
            return self.leaf(names)
        a = self.expr(names, depth - 1)
        b = self.expr(names, depth - 1)
        kind = r.randrange(19)
        t = r.choice("uU")
        if kind < 7:
            return f"(({t}){a}{r.choice('+-*&|^+-')}({t}){b})"
        if kind == 7:
            return f"((U){a}<<((u){b}&63))"
        if kind == 8:
            return f"(({r.choice(['u', 'int'])}){a}>>((u){b}&31))"
        if kind == 9:
            return f"(({r.choice('UL')}){a}>>((u){b}&63))"
        if kind == 10:
            return f"(({t}){a}{r.choice('/%')}(({t}){b}|1))"
        if kind == 11:
            return f"(((int){a}>>1){r.choice('/%')}((int)((u){b}&0xffff)+3))"
        if kind == 12:
            t = r.choice(["u", "int", "U", "L", "short", "unsigned char"])
            return f"(({t}){a}{r.choice(COMPARISONS)}({t}){b})"
        if kind == 13:
            return f"({self.expr(names, depth - 1)}?(U){a}:(U){b})"
        if kind == 14:
            return f"(({r.choice(INT_TYPES)}){a})"
        if kind == 15:
            return f"({r.choice(['~', '!', '-(U)'])}{a})"
        if kind == 16:
            mask = (1 << r.randrange(1, 12)) - 1
            return f"((u){a}>>{r.randrange(1, 20)}&{mask})"
        if kind == 17:
            n = r.randrange(1, 32)
            return f"(((u){a}<<{n})|((u){b}>>{32 - n}))"
        return "(" + r.choice(CALLS) % a + ")"

    def call(self, function, names):
        name, types, result = function
        args = []
        for t in types:
            e = self.expr(names, 1)
            if t == "u*":
                args.append(f"ga+((u){e}&7)")
            elif t == "struct s2":
                args.append(f"(struct s2){{(short){e},3,(u){self.expr(names, 1)}}}")
            elif t == "struct s5":
                w = self.expr(names, 1)
                args.append(f"(struct s5){{{{1,2,(u){e},4,5}},(U){w}}}")
            elif t == "double":
                args.append(f"(double)(int){e}")
            else:
                args.append(f"({t}){e}")
        text = f"{name}({','.join(args)})"
        if result == "double":
            return f"(U)(L)({text}/1024)"
        return text + {"struct s2": ".c", "struct s5": ".w"}.get(result, "")

    def frame_objects(self, names):
        """Large, variable-sized and over-aligned objects on the stack."""
        r = self.r
        lines = []
        if r.random() < 0.35:
            n = r.choice([40, 300, 9000, 20000])
            n = n if n <= self.words else 40
            self.words -= n
            lines.append(
                f"volatile u big[{n}]; big[{n - 1}]=(u){self.expr(names, 1)};"
                f" big[1]=7; mix(big[{n - 1}]+big[1]);"
            )
        if r.random() < 0.35:
            lines.append(
                f"u vn=((u){self.expr(names, 1)}&31)+4;"
                " u *vp=__builtin_alloca(vn*4);"
                f" for(u i=0;i<vn;i++) vp[i]=i*(u){r.choice(names)};"
                " mix(vp[vn-1]);"
            )
        if r.random() < 0.25:
            lines.append(
                "u al[4] __attribute__((aligned(64)));"
                f" al[3]=(u){self.expr(names, 1)};"
                ' __asm__ volatile("" : : "r"(al) : "memory");'
                " mix(al[3]+((u)(__UINTPTR_TYPE__)al&63));"
            )
        return lines

    def loop_statement(self, names):
        value = self.expr(names, 1)
        return self.r.choice(
            [
                f"mix({value})",
                f"ga[i]=(u){value}",
                f"gs[i]^=(short){value}",
                f"gc[i]=(signed char){value}",
                "continue",
                "break",
            ]
        )

    def function(self, index):
        r = self.r
        types = [r.choice(ARG_TYPES) for _ in range(r.randrange(1, 10))]
        result = r.choice(RETURN_TYPES)
        names = []
        for i, t in enumerate(types):
            names += [v.format(f"a{i}") for v in ARG_VALUES.get(t, ["{0}"])]
        args = ", ".join(f"{t} a{i}" for i, t in enumerate(types))
        out = [f"__attribute__((noinline)) {result} f{index}({args}) {{"]
        locals_ = r.choice([2, 4, 14, 26])
        for i in range(locals_):
            out.append(f"  {r.choice(INT_TYPES)} l{i}={self.expr(names, 2)};")
            names.append(f"l{i}")
        out += ["  " + line for line in self.frame_objects(names)]
        out.append(f"  for(u i=0;i<((u){r.choice(names)}&7);i++) {{")
        for _ in range(3):
            inner = names + ["i"]
            out.append(f"    l{r.randrange(locals_)}+={self.expr(inner, 2)};")
            condition = self.expr(inner, 2)
            out.append(f"    if({condition}) {self.loop_statement(names)};")
        out.append("  }")
        out.append(f"  switch((u){self.expr(names, 1)}%9) {{")
        for c in range(8):
            end = " break;" if r.random() < 0.7 else ""
            out.append(f"  case {c}: mix({self.expr(names, 1)});{end}")
        out.append("  }")
        if self.functions and r.random() < 0.8:
            out.append(f"  mix({self.call(self.functions[-1], names)});")
        out.append(f"  mix(l{locals_ - 1});")
        returned = {
            "struct s2": "(struct s2){(short)l0,1,(u)l1}",
            "struct s5": "(struct s5){{(u)l0},(U)l1}",
            "double": "(double)(int)l0",
        }.get(result) or f"({result}){self.expr(names, 2)}"
        out += [f"  return {returned};", "}"]
        self.functions.append((f"f{index}", types, result))
        return out

    def program(self):
        out = [PROLOGUE.strip()]
        for i in range(5):
            out += self.function(i)
        out.append("u test(u x, u y, U z) {")
        out.append("  cs=x|1;")
        out.append("  for(u i=0;i<16;i++) { ga[i]=x*i+y;")
        out.append("    gs[i]=(short)(y>>i); gc[i]=(signed char)(x>>i); }")
        for f in self.functions:
            out.append(f"  mix({self.call(f, ['x', 'y', 'z'])});")
        out.append("  mix(va(6,x,y,(u)z,4,x^y,6)); sort(ga,16,x&1?cmp:rcmp);")
        out.append("  for(u i=0;i<16;i++) mix(ga[i]+gs[i]+gc[i]);")
        out.append("  mix(fib(x&7)); for(u i=0;i<sizeof str;i++) mix(str[i]);")
        out.append("  return cs;")
        out.append("}")
        return "\n".join(out) + "\n"


def generate(seed, **options):
    return Generator(seed, **options).program()


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit("usage: gen_program.py seed")
    sys.stdout.write(generate(int(sys.argv[1])))
