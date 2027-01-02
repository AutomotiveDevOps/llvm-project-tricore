#!/usr/bin/env python3
# ===----------------------------------------------------------------------===##
#
# Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
# See https://llvm.org/LICENSE.txt for license information.
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# ===----------------------------------------------------------------------===##
"""Run random C programs on tricore-sim and compare them with the same C on the host.

Each program is compiled by the host compiler to get the expected results, and
by Clang for TriCore at some optimization levels. The TriCore program checks its
own results on the simulator. With --gcc, a TriCore GCC compiles each program too. If both
compilers fail, suspect the simulator or the program and not Clang.

A mismatch is a finding to explain. It is not proof that Clang is wrong, because
the simulator is not the specification. The sources of each failing program are kept.

Example:
  run_differential.py --clang build/bin/clang --seeds 0:1000

Reference: plans/20270101_020043_tricore-llvm-backend.md, "Execution tests";
TC-QA-007, TC-QLF-002.
"""

import argparse
import concurrent.futures
import os
import random
import shutil
import struct
import subprocess
import sys

import gen_float_program
import gen_loop_program
import gen_program
import simulator

HERE = os.path.dirname(os.path.abspath(__file__))
LEVELS = ["-O0", "-O1", "-O2", "-O3", "-Os", "-Oz"]
CFLAGS = ["-w", "-fwrapv", "-fno-strict-aliasing", "-ffp-contract=off"]
BARE = ["-ffreestanding", "-nostartfiles", "-nostdlib"]

PROTOTYPE = "unsigned test(unsigned, unsigned, unsigned long long);\n"
CASES = (
    "static const struct { unsigned x, y; unsigned long long z; %s } t[] = {\n%s};\n"
)
HOST_MAIN = """#include <stdio.h>
int main(void) {
  for (unsigned i = 0; i < sizeof t / sizeof *t; i++) {
    SKIP = 0;
    unsigned r = test(t[i].x, t[i].y, t[i].z);
    printf("%u %d\\n", r, SKIP);
  }
}
"""
# The exit code is 0, or 1 + the number of the first wrong case.
TARGET_MAIN = """volatile unsigned got;
int main(void) {
  for (unsigned i = 0; i < sizeof t / sizeof *t; i++)
    if ((got = test(t[i].x, t[i].y, t[i].z)) != t[i].want)
      return i + 1;
  return 0;
}
"""
# The functions that a freestanding C program must supply.
RUNTIME = """typedef __SIZE_TYPE__ Z;
void *memcpy(void *d, const void *s, Z n) {
  volatile char *a = d;
  const char *b = s;
  while (n--) *a++ = *b++;
  return d;
}
void *memset(void *d, int c, Z n) {
  volatile char *a = d;
  while (n--) *a++ = c;
  return d;
}
"""


def run(command, timeout=120):
    try:
        p = subprocess.run(command, capture_output=True, text=True, timeout=timeout)
        return p.returncode, p.stdout, p.stderr
    except subprocess.TimeoutExpired:
        return "timeout", "", ""


def write(path, text):
    with open(path, "w") as f:
        f.write(text)
    return path


def float_word(r):
    special = [0, 1 << 31, 1, 0x80000001, 0x7FFFFF, 0x800000, 0x3F800000]
    special += [0x7F800000, 0xFF800000, 0x7FC00000, 0x7F7FFFFF, 0x4B800000]
    if r.random() < 0.3:
        return r.choice(special)
    if r.random() < 0.5:
        return r.getrandbits(32)
    return struct.unpack("<I", struct.pack("<f", r.uniform(-100, 100)))[0]


def inputs(seed, count, is_float):
    r = random.Random(seed)
    special = [0, 1, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF]
    word = lambda: r.choice(special) if r.random() < 0.2 else r.getrandbits(32)
    if is_float:
        word = lambda: float_word(r)
    return [(word(), word(), word() | word() << 32) for _ in range(count)]


def check_seed(seed, o):
    """Return (number of runs, undefined results of GCC, messages)."""
    d = os.path.join(o.work, str(seed))
    os.makedirs(d, exist_ok=True)
    path = lambda name: os.path.join(d, name)
    generator = gen_float_program if o.float else gen_program
    if o.loops:
        generator = gen_loop_program
    source = write(path("test.c"), generator.generate(seed))
    cases = inputs(seed, o.cases, o.float)
    table = "".join("  {%du, %du, %dull},\n" % c for c in cases)
    skip = "extern int den;\n#define SKIP den\n" if o.float else "static int SKIP;\n"
    write(path("host.c"), skip + PROTOTYPE + CASES % ("", table) + HOST_MAIN)
    code, _, err = run(
        [o.host_cc, "-O1", *CFLAGS, source, path("host.c"), "-o", path("host"), "-lm"]
    )
    if code:
        return 0, 0, [f"{seed}: host compiler: {err[:300]}"]
    code, out, _ = run([path("host")])
    want = [line.split() for line in out.splitlines()]
    if code or len(want) != len(cases):
        return 0, 0, [f"{seed}: host program: exit {code}"]
    used = [(*c, w) for c, (w, skipped) in zip(cases, want) if skipped == "0"]
    if not used:
        shutil.rmtree(d)
        return 0, 0, []
    table = "".join("  {%du, %du, %dull, %su},\n" % c for c in used)
    main = write(
        path("main.c"), PROTOTYPE + CASES % ("unsigned want;", table) + TARGET_MAIN
    )

    # The levels rotate with the seed, so that any range of seeds covers all.
    levels = [LEVELS[(seed + i * 5) % len(LEVELS)] for i in range(o.levels)]
    jobs = [("clang", level) for level in levels]
    if o.gcc:
        jobs.append(("gcc", levels[0].replace("-Oz", "-Os")))
    runs, undefined, messages = 0, 0, []
    for compiler, level in jobs:
        elf = path(f"{compiler}{level}.elf")
        if compiler == "clang":
            command = [o.clang, "--target=tricore-none-eabi", f"-mcpu={o.mcpu}"]
            libs = ["-lclang_rt.builtins"]
            if o.float:  # so that fmaf is an instruction
                command.append("-fno-math-errno")
        else:
            command = [o.gcc, f"-mcpu={o.gcc_mcpu}"]
            libs = ["-lgcc"]
        command += [level, *CFLAGS, *BARE, *o.cflags, "-T", f"{HERE}/tc375.ld"]
        command += [o.crt0, source, main, o.runtime, *libs, "-o", elf]
        code, _, err = run(command)
        if code:
            messages.append(f"{seed} {compiler} {level}: compiler: {err[:300]}")
            continue
        code = simulator.run(o.simulator, elf, o.timeout)
        if compiler == "gcc" and "undefined result for a bit field" in str(code):
            # GCC uses EXTR.U with a variable position for (short)(x >> n). The
            # result is undefined if position + width > 32 (volume 2, EXTR.U).
            undefined += 1
            continue
        runs += 1
        if code:
            what = code
            if isinstance(code, int):
                what = f"case {code - 1}" if code < 128 else f"trap {code}"
            messages.append(f"{seed} {compiler} {level}: WRONG: {what}")
        os.remove(elf)
    if not messages:
        shutil.rmtree(d)
    return runs, undefined, messages


def main():
    p = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    p.add_argument("--clang", required=True)
    p.add_argument("--gcc", help="a TriCore GCC to compare with")
    p.add_argument("--gcc-mcpu", default="tc39xx")
    p.add_argument("--host-cc", default="cc")
    p.add_argument("--simulator", default="tricore-sim", help="of tricore-rs")
    p.add_argument("--mcpu", default="tc162p")
    p.add_argument("--seeds", default="0:100", metavar="FIRST:LAST")
    p.add_argument("--levels", type=int, default=2, help="levels for each program")
    p.add_argument("--cases", type=int, default=8, help="inputs for each program")
    p.add_argument("--timeout", type=int, default=30, help="seconds for each run")
    p.add_argument("--jobs", type=int, default=os.cpu_count())
    p.add_argument("--work", default="tricore-differential")
    p.add_argument("--float", action="store_true", help="test the FPU")
    p.add_argument("--loops", action="store_true", help="test loops over arrays")
    p.add_argument("--cflags", action="append", default=[])
    o = p.parse_args()
    first, last = map(int, o.seeds.split(":"))
    if not 1 <= o.cases <= 126 or not 1 <= o.levels <= len(LEVELS):
        p.error("--cases must be 1 to 126 and --levels 1 to 6")
    os.makedirs(o.work, exist_ok=True)
    target = [o.clang, "--target=tricore-none-eabi", f"-mcpu={o.mcpu}", "-c"]
    o.crt0 = os.path.join(o.work, "crt0.o")
    o.runtime = os.path.join(o.work, "runtime.o")
    runtime_c = write(os.path.join(o.work, "runtime.c"), RUNTIME)
    subprocess.run([*target, f"{HERE}/crt0.S", "-o", o.crt0], check=True)
    subprocess.run(
        [*target, "-O1", "-ffreestanding", runtime_c, "-o", o.runtime], check=True
    )

    runs = undefined = failures = 0
    with concurrent.futures.ThreadPoolExecutor(o.jobs) as pool:
        check = lambda seed: check_seed(seed, o)
        for n, skipped, messages in pool.map(check, range(first, last)):
            runs += n
            undefined += skipped
            failures += len(messages)
            for m in messages:
                print(m, flush=True)
    print(f"programs {last - first}, runs {runs}, failures {failures}")
    if o.gcc:
        print(f"GCC programs with an undefined result: {undefined}")
    return failures != 0


if __name__ == "__main__":
    sys.exit(main())
