#!/usr/bin/env python3
# ===----------------------------------------------------------------------===##
#
# Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
# See https://llvm.org/LICENSE.txt for license information.
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# ===----------------------------------------------------------------------===##
"""Generate a random C program with loops over arrays.

The loops have different element types, steps, directions and counts, so that
post-increment addressing, shared array addresses, JNED and JNEI are used. All
accesses are inside of the arrays.

Plans: 13@plans/20270101_223954_array-loops-post-increment.md
"""

import random

TYPES = ["signed char", "unsigned char", "short", "unsigned short", "int", "u", "U"]
SIZE = 64
HEAD = "typedef unsigned u; typedef unsigned long long U;\n"


def generate(seed):
    r = random.Random(seed)
    types = [r.choice(TYPES) for _ in range(4)]
    out = [HEAD]
    for i, t in enumerate(types):
        out.append(f"static {r.choice(['', '', 'volatile '])}{t} g{i}[{SIZE}];\n")
    out.append("static int m[8][8];\n")
    names = []
    for f in range(r.randrange(3, 7)):
        a, b = r.sample(range(4), 2)
        step = r.choice([1, 1, 1, 2, 3, 5, 8])
        count = r.randrange(1, (SIZE - 4) // step + 1)
        last = (count - 1) * step
        operation = r.choice(["+", "^", "-", "*"])
        expression = f"(u)p[{r.randrange(4)}] {operation} (u)q[{r.randrange(4)}]"
        store = r.choice(
            ["", f"p[{r.randrange(4)}] = s;", f"q[{r.randrange(4)}] = s >> 3;"]
        )
        kind = r.randrange(6)
        n = r.choice([str(count), f"(n % {count}u + 1)"])
        start = f"{types[a]} *p = P; {types[b]} *q = Q; u s = n;"
        if kind == 0:  # pointers forwards
            body = f"for (u i = {n}; i; i--) {{ s += {expression}; {store}"
            body += f" p += {step}; q += {step}; }}"
        elif kind == 1:  # pointers backwards
            body = f"p += {last}; q += {last}; for (u i = {n}; i; i--) {{"
            body += f" s ^= {expression}; {store} p -= {step}; q -= {step}; }}"
        elif kind == 2:  # a shared index
            body = f"for (u i = 0; i < {n}; i++) {{ s = s * 3 + "
            body += f"((u)p[i*{step}+{r.randrange(4)}] {operation} (u)q[i]);"
            body += f" {store.replace('[', '[i+')} }}"
        elif kind == 3:  # the counter is also used in the loop and after it
            body = f"u i = {n}; do {{ s += (u)p[i] * i; {store} }} while (--i);"
            body += " s += i;"
        elif kind == 4:  # an early exit, so that the pointers are used after it
            body = f"u i; for (i = 0; i < {n}; i++) {{ s += (u)*p++; "
            body += "if ((s & 31) == 7) break; *q++ = s; }"
            body += " s = s * 31 + (u)(p - P) * 7 + (u)(q - Q) + i;"
        else:  # a matrix, with elements at a constant distance
            i, j = r.randrange(8), r.randrange(8)
            body = f"for (int i = 0; i < 8; i++) {{ int t = 0;"
            body += f" for (int k = 0; k < 8; k++) t += m[i][k] * m[k][{j}];"
            body += f" m[i][{i}] = t + (int)p[i]; s += m[n & 7][{j}] - m[i][{i}]; }}"
        out.append(
            f"static __attribute__((noinline)) u f{f}({types[a]} *P, "
            f"{types[b]} *Q, u n) {{\n  {start}\n  {body}\n  return s;\n}}\n"
        )
        names.append(f"  r = r * 31 + f{f}(({types[a]} *)g{a}, ({types[b]} *)g{b}, r);\n")
    out.append("u test(u x, u y, U z) {\n  u r = x;\n")
    out.append(f"  for (u i = 0; i < {SIZE}; i++) {{\n")
    for i, t in enumerate(types):
        out.append(f"    g{i}[i] = (x ^ i * 2654435761u) + y * i + (u)(z >> {i * 9});\n")
    out.append("    m[i / 8][i % 8] = (x >> (i & 15)) ^ y;\n  }\n")
    out += names
    out.append(f"  for (u i = 0; i < {SIZE}; i++)\n    r = r * 33 + m[i / 8][i % 8]")
    out += [f" + (u)g{i}[i] * {i + 3}" for i in range(4)]
    out.append(";\n  return r;\n}\n")
    return "".join(out)


if __name__ == "__main__":
    import sys

    print(generate(int(sys.argv[1])))
