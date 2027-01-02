#!/usr/bin/env python3
# ===----------------------------------------------------------------------===##
#
# Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
# See https://llvm.org/LICENSE.txt for license information.
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# ===----------------------------------------------------------------------===##
"""Divide 64-bit integers on tricore-sim with the runtime library.

Python computes the expected quotient and remainder. The operands are values near
powers of two, values for which an estimate of the quotient is wrong, and random
values of every length. The program calls each division function of the library.

Plans: 7@plans/20270101_225930_fast-64-bit-division.md
Requirements: TC-RT-003 reqs/sss/TC-RT.sdoc
"""

import argparse
import concurrent.futures
import os
import random
import subprocess
import sys

import simulator

HERE = os.path.dirname(os.path.abspath(__file__))
MASK = (1 << 64) - 1
ROWS = 20000
PROGRAM = """typedef unsigned long long U; typedef long long L;
U __udivmoddi4(U, U, U *);
L __divmoddi4(L, L, L *);
static const struct { U n, d, q, r, sq, sr; } t[] = {
%s};
volatile unsigned row;
int main(void) {
  for (unsigned i = 0; i < sizeof t / sizeof *t; i++) {
    U n = t[i].n, d = t[i].d, r;
    L sr;
    row = i;
    if (n / d != t[i].q) return 1;
    if (n %% d != t[i].r) return 2;
    if (__udivmoddi4(n, d, &r) != t[i].q || r != t[i].r) return 3;
    if (__udivmoddi4(n, d, 0) != t[i].q) return 4;
    if (n == 1ull << 63 && d == ~0ull) continue;  /* signed overflow */
    if ((L)n / (L)d != (L)t[i].sq) return 5;
    if ((L)n %% (L)d != (L)t[i].sr) return 6;
    if (__divmoddi4(n, d, &sr) != (L)t[i].sq || sr != (L)t[i].sr) return 7;
  }
  return 0;
}
"""


def signed(x):
    return x - (1 << 64) if x >> 63 else x


def special():
    """All pairs of values near powers of two."""
    values = {0, 3, 5, 7, 10, 1000, 0xFFFF0001, 0x123456789ABCDEF}
    for bit in (0, 1, 8, 16, 29, 30, 31, 32, 33, 34, 35, 47, 61, 62, 63, 64):
        values |= {((1 << bit) + i) & MASK for i in (-2, -1, 0, 1, 2)}
    return [(n, d) for n in sorted(values) for d in sorted(values) if d]


def pair(r):
    d = max(1, r.getrandbits(r.randint(1, 64)))
    if r.random() < 0.4:
        # The estimate ignores the lower bits of the divisor.
        d |= (1 << max(0, d.bit_length() - 31)) - 1
    kind = r.randrange(3)
    if kind == 0:
        return r.getrandbits(r.randint(1, 64)), d
    # A dividend close to a multiple of the divisor, with a large quotient.
    q = MASK // d
    q = max(0, q - r.getrandbits(3)) if kind == 1 else r.randint(0, q)
    return max(0, min(MASK, q * d + r.randint(-2, 2))), d


def check(job):
    number, level, pairs, o = job
    rows = []
    for n, d in pairs:
        a, b = signed(n), signed(d)
        q = abs(a) // abs(b) * (-1 if (a < 0) != (b < 0) else 1)
        values = (n, d, n // d, n % d, q & MASK, (a - q * b) & MASK)
        rows.append("{%s},\n" % ",".join(f"{v:#x}ull" for v in values))
    base = os.path.join(o.work, f"division{number}{level}")
    with open(base + ".c", "w") as f:
        f.write(PROGRAM % "".join(rows))
    command = [o.clang, "--target=tricore-none-eabi", f"-mcpu={o.mcpu}", level]
    command += ["-ffreestanding", "-nostartfiles", "-nostdlib"]
    command += ["-T", f"{HERE}/tc375.ld", f"{HERE}/crt0.S", base + ".c"]
    command += ["-lclang_rt.builtins", "-o", base + ".elf"]
    subprocess.run(command, check=True)
    code = simulator.run(o.simulator, base + ".elf")
    if not code:
        os.remove(base + ".c")
        os.remove(base + ".elf")
    return f"{base}.c: result {code}" if code else None


def main():
    p = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    p.add_argument("--clang", required=True)
    p.add_argument("--simulator", default="tricore-sim", help="of tricore-rs")
    p.add_argument("--mcpu", default="tc162p")
    p.add_argument("--programs", type=int, default=8, help=f"{ROWS} divisions each")
    p.add_argument("--seed", type=int, default=0)
    p.add_argument("--jobs", type=int, default=os.cpu_count())
    p.add_argument("--work", default="tricore-division")
    o = p.parse_args()
    os.makedirs(o.work, exist_ok=True)
    pairs = special()
    jobs = [(0, level, pairs, o) for level in ("-O0", "-O2")]
    for i in range(1, o.programs + 1):
        r = random.Random(o.seed * 1000 + i)
        jobs.append((i, "-O2", [pair(r) for _ in range(ROWS)], o))
    with concurrent.futures.ThreadPoolExecutor(o.jobs) as pool:
        failures = [m for m in pool.map(check, jobs) if m]
    for m in failures:
        print(m)
    print(f"pairs {len(pairs) + o.programs * ROWS}, failures {len(failures)}")
    return bool(failures)


if __name__ == "__main__":
    sys.exit(main())
