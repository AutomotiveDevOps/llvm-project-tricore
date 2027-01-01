#!/usr/bin/env python3
# Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
# See https://llvm.org/LICENSE.txt for license information.
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""Account for every runtime function that LLVM can call on TriCore.

Each name that LLVM lists for the target is in the compiler-rt builtins
archive, or belongs to one of the groups in OUTSIDE. Any other name is an
error, and so is an undefined symbol of the archive that is not in EXTERNAL.

  check_runtime_symbols.py --bin build/bin libclang_rt.builtins.a

Reference: plans/20270101_020043_tricore-llvm-backend.md, "compiler-rt
builtins"; TC-RT-001.
"""
import argparse
import re
import subprocess
import sys

TRIPLE = "tricore-unknown-none-eabi"

# Symbols that the archive itself may need from outside. __builtin_trap calls
# abort, because no instruction is a plain trap. Only the functions that
# check for overflow, such as __addvsi3, get there.
EXTERNAL = {"abort"}

MATH = (
    "acos asin atan atan2 cabs cbrt ceil copysign cos cosh exp exp10 exp2 fdim "
    "floor fma fmax fmaximum fmaximum_num fmin fminimum fminimum_num fmod "
    "frexp ldexp llrint llround log log10 log2 lrint lround modf nan nearbyint "
    "nexttoward pow remainder remquo rint round roundeven scalbln scalbn sin "
    "sinh sqrt tan tanh tgamma trunc"
).split()

# Who provides what the archive does not have. The first match applies.
OUTSIDE = [
    (
        "C library",
        r"(__)?mem(cpy|move|set)(_chk)?|malloc|calloc|free"
        r"|fe[gs]et(env|mode)|__stack_chk_(fail|guard)",
    ),
    ("C math library", "(%s)f?" % "|".join(MATH)),
    (
        "atomic library",
        r"__atomic_\w+|__llvm_mem\w+_element_unordered_atomic_\d+",
    ),
    (
        "done by instructions",
        r"__(ashl|ashr|lshr|mul|neg)[qhs]i[23]|__u?(div|mod)[qh]i3",
    ),
    # The ABI has no 128-bit integer, quad-precision or bfloat type.
    ("no such type", r"__\w*(ti|tf|bf)\w*\d?"),
    # Half precision goes through float.
    ("done through float", r"__float(un)?[sd]ihf|__fix(uns)?hf[sd]i"),
    (
        "not supported",
        r"_Unwind_\w+|__cxa_end_cleanup|__llvm_deoptimize|__clear_cache",
    ),
]


def run(*command, text=""):
    return subprocess.run(
        command, input=text, capture_output=True, text=True, check=True
    ).stdout


def symbols(nm, archive, which):
    lines = run(nm, which, "--format=just-symbols", archive).split("\n")
    return {l for l in lines if l and not l.endswith(":")}


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--bin", required=True, help="path of opt and llvm-nm")
    parser.add_argument("archive", help="the builtins archive")
    args = parser.parse_args()

    module = run(
        args.bin + "/opt",
        "-S",
        "-passes=declare-runtime-libcalls",
        text='target triple = "%s"\n' % TRIPLE,
    )
    calls = set(re.findall(r"^(?:declare .*?|)@([\w.]+)", module, re.M))
    if not calls:
        sys.exit("error: opt lists no runtime functions")
    nm = args.bin + "/llvm-nm"
    defined = symbols(nm, args.archive, "--defined-only")
    undefined = symbols(nm, args.archive, "--undefined-only") - defined

    groups = {"compiler-rt builtins": calls & defined}
    unknown = []
    for name in sorted(calls - defined):
        for group, pattern in OUTSIDE:
            if re.fullmatch(pattern, name):
                groups.setdefault(group, set()).add(name)
                break
        else:
            unknown.append(name)

    for group, names in groups.items():
        print("%4d %s" % (len(names), group))
    for name in unknown:
        print("error: nothing provides", name, file=sys.stderr)
    for name in sorted(undefined - EXTERNAL):
        print("error: the archive needs", name, file=sys.stderr)
    return bool(unknown or undefined - EXTERNAL)


if __name__ == "__main__":
    sys.exit(main())
