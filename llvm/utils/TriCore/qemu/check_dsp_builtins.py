#!/usr/bin/env python3
# ===----------------------------------------------------------------------===##
#
# Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
# See https://llvm.org/LICENSE.txt for license information.
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# ===----------------------------------------------------------------------===##
"""Check the results of the TriCore DSP builtins on QEMU.

The expected results come from the operation text of volume 2 of the TC1.6.2
core architecture manual, which this script translates to Python. The manual is
not part of LLVM. Convert it with `pdftotext -layout`. A few operations with
control flow are transcribed by hand below.

Example:
  check_dsp_builtins.py --clang build/bin/clang --manual volume2.txt

Reference: plans/20270101_020043_tricore-llvm-backend.md, "QEMU tests";
TC-EXT-006, TC-QLF-016.
"""

import argparse
import concurrent.futures
import csv
import os
import random
import re
import struct
import subprocess
import sys
from fractions import Fraction

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import gen_dsp_builtins
from run_differential import write


# Values of the operation text: integers of any size, with a width where the
# text gives one.


class Bits(int):
    def __new__(cls, value, width):
        self = super().__new__(cls, value)
        self.width = width
        return self


def signed(value, width):
    value &= (1 << width) - 1
    return value - (value >> (width - 1) << width)


def part(value, high, low):
    width = high - low + 1
    return Bits(signed(value >> low, width), width)


def upart(value, high, low):
    width = high - low + 1
    return Bits(value >> low & ((1 << width) - 1), width)


def cat(*parts):
    value = width = 0
    for p in parts:
        value = value << p.width | p & ((1 << p.width) - 1)
        width += p.width
    return Bits(signed(value, width), width)


def same(value, bits, width):
    return value & ((1 << width) - 1) == bits


def ssov(x, y):
    return Bits(max(-(1 << (y - 1)), min(x, (1 << (y - 1)) - 1)), y)


def suov(x, y):
    return Bits(max(0, min(x, (1 << y) - 1)), y)


def leading_zeros(x):
    return x.width - (x & ((1 << x.width) - 1)).bit_length()


def leading_ones(x):
    return leading_zeros(Bits(~x, x.width))


def leading_signs(x):
    return leading_ones(x) if x < 0 else leading_zeros(x)


def reverse(x, width):
    return sum((x >> i & 1) << (width - 1 - i) for i in range(width))


def read_operation_texts(path):
    """Return {(mnemonic, operands): lines of the operation}."""
    lines = open(path).read().split("\n")
    head = re.compile(
        r"^\s{0,3}([A-Z][A-Z0-9]*(?:\.[A-Z]+)?)\s{2,}([DEA]\[[abcd]\].*?)\s*\(\w+\)\s*$"
    )
    end = re.compile(r"^\s*(Status Flags|Examples|See Also)")
    page = re.compile(
        r"^(User Manual|TriCoreTM|32-bit Unified|Instruction Set$|RESTRICTED"
        r"|[\d\s-]+$|[a-z]\s{2,})"
    )
    texts, current = {}, None
    for line in lines:
        m = head.match(line)
        if m:
            key = (m.group(1), re.sub(r"\s", "", m.group(2)))
            current = texts.setdefault(key, []) if key not in texts else None
        elif end.match(line):
            current = None
        elif current is not None:
            line = line.strip()
            # A line such as "32 + (16L * 16U) --> 32" gives only the sizes.
            sizes = "-->" in line or re.match(r"\d+[UL]? [^=]*>", line)
            if line and not page.match(line) and not sizes:
                current.append(re.sub(r"\s+", " ", line.split("//")[0]).strip())
    return texts


def split_top(text, separators):
    """Split at separators that are in no bracket. Return parts and separators."""
    parts, found, depth = [""], [], 0
    for c in text:
        depth += (c in "([{") - (c in ")]}")
        if depth == 0 and c in separators:
            parts.append("")
            found.append(c)
        else:
            parts[-1] += c
    return parts, found


def ternary(text):
    """Translate `c ? a : b`, also inside parentheses."""
    parts, found = split_top(text, "?:")
    if found == ["?", ":"] or found == ["?", "?"]:  # the second is an erratum
        c, a, b = map(ternary, parts)
        return f"(({a}) if ({c}) else ({b}))"
    out, i = "", 0
    while i < len(text):
        if text[i] == "(":
            depth, j = 1, i + 1
            while depth:
                depth += (text[j] == "(") - (text[j] == ")")
                j += 1
            out += "(" + ternary(text[i + 1 : j - 1]) + ")"
            i = j
        else:
            out += text[i]
            i += 1
    return out


def translate(lines, unsigned):
    """Translate assignments to Python. Return None if there is other text."""
    text = " ".join(lines).replace("’", "'")
    # Errors in the brackets of the manual.
    text = text.replace("{15:0]", "[15:0]").replace("[15:0)", "[15:0])")
    text = text.replace("]]", "]").replace("[31:16]), 16'b0}", "[31:16], 16'b0}")
    # EQANY.H combines the upper halfword with itself.
    text = text.replace(
        "result_halfword1 OR result_halfword1", "result_halfword1 OR result_halfword0"
    )
    if re.search(r"\b(if|For)\b", text):
        return None
    take = "upart" if unsigned else "part"
    code = []
    for statement in re.split(r";\s*", text):
        statement = statement.strip()
        if not statement:
            continue
        m = re.match(r"^([\w\[\]:]+)\s*=\s*([^=].*)$", statement)
        if not m:
            return None
        target, value = m.groups()
        value = re.sub(r"\[(\d+)\](?!:)", r"[\1:\1]", value)
        value = re.sub(
            r"([DE]\[\w\]\[\d+:\d+\]) == ([0-9A-F]+)H",
            lambda k: f"same({k[1]},0x{k[2]},16)",
            value,
        )
        value = re.sub(
            r"(\d+)'h([0-9A-F_]+)",
            lambda k: f"Bits({int(k[2].replace('_', ''), 16)},{k[1]})",
            value,
        )
        value = re.sub(r"(\d+)'b0", r"Bits(0,\1)", value)
        value = re.sub(r"\b([0-9][0-9A-F]*)H\b", r"0x\1", value)
        value = ternary(value)
        value = value.replace("{", "cat(").replace("}", ")")
        value = re.sub(
            r"\b([DE])\[([abd])\]\[(\d+):(\d+)\]", rf"{take}(\2,\3,\4)", value
        )
        value = re.sub(r"\bD\[([abd])\]", rf"{take}(\1,31,0)", value)
        value = re.sub(r"\bE\[([abd])\]", rf"{take}(\1,63,0)", value)
        value = re.sub(r"\b(result\w*)\[(\d+):(\d+)\]", r"part(\1,\2,\3)", value)
        value = re.sub(r"(ssov\([^()]*\))\[(\d+):(\d+)\]", r"part(\1,\2,\3)", value)
        value = value.replace(" AND ", " and ").replace(" OR ", " or ")
        value = value.replace("zero_ext(", "int(")
        m = re.match(r"^[DE]\[c\](?:\[(\d+):(\d+)\])?$", target)
        if m and m[1]:
            code.append(
                f"c |= (({value}) & {(2 << int(m[1]) - int(m[2])) - 1}) << {m[2]}"
            )
        elif m:
            code.append(f"c = {value}")
        else:
            code.append(f"{target} = {value}")
    source = "c = 0\n" + "\n".join(code)
    compiled = compile(source, "operation", "exec")

    def function(a=0, b=0, d=0, n=0):
        scope = dict(globals(), a=a, b=b, d=d, n=n)
        exec(compiled, scope)
        return scope["c"]

    function.source = source
    return function


# The operations with control flow, by the same text.


def crcn(a, b, d, n):
    bits, width = (a >> 12 & 15) + 1, (a & 7) + 1
    generator = a >> 16 & ((1 << bits) - 1)
    invert, little = a >> 9 & 1, a >> 8 & 1
    data = b & ((1 << width) - 1)
    if little:
        data = reverse(data, width)
    seed = d & ((1 << bits) - 1)
    if invert:
        seed ^= (1 << bits) - 1
    size = max(bits, width)
    value = data << (size - width) ^ seed << (size - bits)
    for _ in range(width):
        value <<= 1
        if value >> size:
            value ^= 1 << size | generator << (size - bits)
    value >>= size - bits
    return value ^ (((1 << bits) - 1) if invert else 0)


def index_of_best(better, take):
    def function(a, b, d, n):
        low, high, best = take(b, 15, 0), take(b, 31, 16), take(d, 47, 32)
        index = d & 0xFFFF
        found = d >> 16 & 0xFFFF
        if (low == high or better(low, high)) and better(low, best):
            best, found = low, index
        elif better(high, low) and better(high, best):
            best, found = high, index + 1
        return (best & 0xFFFF) << 32 | (found & 0xFFFF) << 16 | (index + 2) & 0xFFFF

    return function


def shift_halves(take):
    def function(a, b, d, n):
        count = part(b, 4, 0)
        shift = lambda x: x << count if count >= 0 else x >> -count
        return cat(Bits(shift(take(a, 31, 16)), 16), Bits(shift(take(a, 15, 0)), 16))

    return function


def shas(a, b, d, n):
    count, x = part(b, 5, 0), part(a, 31, 0)
    return ssov(x << count if count >= 0 else x >> -count, 32)


def shuffle(a, b, d, n):
    c = 0
    for i in range(4):
        byte = a >> 8 * (n >> 2 * i & 3) & 0xFF
        c |= (reverse(byte, 8) if n >> 8 else byte) << 8 * i
    return c


def unpack(a, b, d, n):
    exponent, fraction = a >> 23 & 0xFF, a & 0x7FFFFF
    if exponent == 255:
        e, m = 255, fraction << 7
    elif exponent == 0:
        e, m = (-126, fraction << 7) if fraction else (-127, 0)
    else:
        e, m = exponent - 127, 1 << 30 | fraction << 7
    return (e & 0xFFFFFFFF) << 32 | m


def real(bits):
    """The value of a float, with denormal values as zero, or None for a NaN."""
    exponent = bits >> 23 & 0xFF
    sign = -1 if bits >> 31 else 1
    if exponent == 255:
        return None if bits & 0x7FFFFF else sign * Fraction(2) ** 200
    if exponent == 0:
        return Fraction(0)
    return sign * Fraction(bits & 0x7FFFFF | 0x800000) * Fraction(2) ** (exponent - 150)


def float_to_q31(rounding):
    def function(a, b, d, n):
        x = real(a)
        if x is None:
            return 0
        x *= Fraction(2) ** -part(b, 8, 0)
        if x > 1 - Fraction(1, 1 << 31):
            return 0x7FFFFFFF
        return -(1 << 31) if x < -1 else ssov(rounding(x * (1 << 31)), 32)

    return function


def q31_to_float(a, b, d, n):
    x = Fraction(signed(a, 32), 1 << 31) * Fraction(2) ** part(b, 8, 0)
    if abs(x) < Fraction(2) ** -126:
        return 1 << 31 if x < 0 else 0
    if abs(x) >= Fraction(2) ** 128:
        return 0xFF800000 if x < 0 else 0x7F800000
    return struct.unpack("<I", struct.pack("<f", float(x)))[0]


def qseed(a, b, d, n):
    """Only the special values. The manual does not give the exact estimate."""
    x = real(a)
    if x is None:
        return 0x7FC00000
    if x == 0:
        return 0xFF800000 if a >> 31 else 0x7F800000
    return 0x7FC00004 if x < 0 else None


greater, less = lambda x, y: x > y, lambda x, y: x < y
SPECIAL = {
    "CRCN": crcn,
    "IXMAX": index_of_best(greater, part),
    "IXMAX.U": index_of_best(greater, upart),
    "IXMIN": index_of_best(less, part),
    "IXMIN.U": index_of_best(less, upart),
    "SH.H": shift_halves(upart),
    "SHA.H": shift_halves(part),
    "SHAS": shas,
    "SHUFFLE": shuffle,
    "UNPACK": unpack,
    "FTOQ31": float_to_q31(round),
    "FTOQ31Z": float_to_q31(int),
    "Q31TOF": q31_to_float,
    "QSEED.F": qseed,
}


def random_word(r):
    kind = r.random()
    if kind < 0.35:
        return r.getrandbits(32)
    if kind < 0.45:
        return struct.unpack("<I", struct.pack("<f", r.uniform(-2, 2)))[0]
    half = lambda: r.choice([0, 1, 0x7FFF, 0x8000, 0x8001, 0xFFFF, r.getrandbits(16)])
    if kind < 0.85:
        return half() << 16 | half()
    return r.choice([0, 1, 31, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, r.getrandbits(6)])


CAST = {"D": "(int)", "E": "(long long)", "f": "to_float", "i": "(int)"}
PROGRAM = """typedef unsigned u; typedef unsigned long long U;
static float to_float(u x) { float f; __builtin_memcpy(&f, &x, 4); return f; }
static u from_float(float f) { u x; __builtin_memcpy(&x, &f, 4); return x; }
%s
static U (*const f[])(u, u, U) = {%s};
static const struct { u i, a, b; U d, want; } t[] = {
%s};
volatile U got;
int main(void) {
  for (u i = 0; i < sizeof t / sizeof *t; i++) {
    got = f[t[i].i](t[i].a, t[i].b, t[i].d);
    if (got != t[i].want) return %s;
  }
  return 0;
}
"""


def wrappers(operation, operands, r):
    """C functions that call the builtin, and the constants in each of them."""
    letters = [re.match(r"[DE]\[(\w)\]", x) for x in operands]
    variants = []
    last = operation.operands[-1]
    if last == 1:
        variants = [("n", 0), ("n", 1)]
    elif last == 511:
        variants = [("n", r.randrange(512)) for _ in range(12)]
    else:
        variants = [(None, 0)]
        if operation.immediate:
            _, low, high = operation.immediate
            values = [low, high, 0, 1] + [r.randint(low, high) for _ in range(4)]
            variants += [(letters[-1][1], v) for v in values]
    functions = []
    for i, (name, value) in enumerate(variants):
        args = []
        for kind, letter in zip(operation.operands, letters):
            constant = letter is None or letter[1] == name
            args.append(str(value) if constant else f"{CAST[kind]}({letter[1]})")
        call = f"__builtin_tricore_{operation.name}({', '.join(args)})"
        call = {"D": "(u)", "i": "(u)", "E": "(U)", "f": "from_float"}[
            operation.result
        ] + f"({call})"
        functions.append(
            f"static __attribute__((noinline)) U f{i}(u a, u b, U d) {{ return {call}; }}"
        )
    return functions, variants


def build_and_run(o, name, functions, rows, result):
    table = "".join("  {%d, %du, %du, %dull, %dull},\n" % row for row in rows)
    pointers = ", ".join(f"f{i}" for i in range(len(functions)))
    source = write(
        os.path.join(o.work, name + ".c"),
        PROGRAM % ("\n".join(functions), pointers, table, result),
    )
    elf = source[:-2] + ".elf"
    command = [o.clang, "--target=tricore-none-eabi", f"-mcpu={o.mcpu}", "-O2"]
    command += ["-ffreestanding", "-nostartfiles", "-nostdlib", "-w"]
    command += ["-T", f"{HERE}/qemu.ld", f"{HERE}/crt0.S", source, "-o", elf]
    subprocess.run(command, check=True)
    return subprocess.run([*o.qemu, "-kernel", elf], timeout=60).returncode


def check(name, operation, operands, model, o):
    r = random.Random(name)
    functions, variants = wrappers(operation, operands, r)
    rows = []
    mask = (1 << (64 if operation.result == "E" else 32)) - 1
    while len(rows) < o.cases:
        i = r.randrange(len(variants))
        a, b, d = random_word(r), random_word(r), random_word(r) | random_word(r) << 32
        values = {"a": a, "b": b, "d": d, "n": 0}
        if variants[i][0]:
            values[variants[i][0]] = variants[i][1]
        want = model(**values)
        if want is not None:
            rows.append((i, a, b, d, want & mask))
    # Find the first wrong row in two steps, because an exit code is small.
    step = -(-len(rows) // 120)
    code = build_and_run(o, name, functions, rows, f"1 + i / {step}")
    if code == 0:
        return len(rows), None
    if code == 128 + 2 * 16 + 1:
        return 0, None
    if code >= 128:
        return len(rows), f"{name}: trap {code}"
    some = rows[(code - 1) * step : code * step]
    row = some[build_and_run(o, name, functions, some, "1 + i") - 1]
    got = 0
    for k in range(0, 64, 7):
        got |= build_and_run(o, name, functions, [row], f"got >> {k} & 127") << k
    i, a, b, d, want = row
    constant = f" {variants[i][0]}={variants[i][1]}" if variants[i][0] else ""
    return len(rows), (
        f"{name}: a={a:#x} b={b:#x} d={d:#x}{constant}: QEMU {got:#x}, manual {want:#x}"
    )


def main():
    p = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    p.add_argument("--clang", required=True)
    p.add_argument("--manual", required=True, help="text of volume 2")
    p.add_argument("--qemu", default="qemu-system-tricore")
    p.add_argument("--qemu-cpu", default="tc37x")
    p.add_argument("--mcpu", default="tc162p")
    p.add_argument("--cases", type=int, default=1000, help="for each builtin")
    p.add_argument("--only", default="", help="a regular expression of names")
    p.add_argument("--jobs", type=int, default=os.cpu_count())
    p.add_argument("--work", default="tricore-dsp")
    o = p.parse_args()
    os.makedirs(o.work, exist_ok=True)
    o.qemu = [o.qemu, "-M", "tricore_testboard", "-cpu", o.qemu_cpu]
    o.qemu += ["-display", "none", "-monitor", "none", "-serial", "none"]

    inventory = gen_dsp_builtins.TARGET / "TriCoreInventory.csv"
    rows = {r["id"]: r for r in csv.DictReader(open(inventory))}
    texts = read_operation_texts(o.manual)
    jobs, failures = [], 0
    for operation in gen_dsp_builtins.read_operations():
        if not re.search(o.only, operation.name):
            continue
        row = rows[operation.id]
        key = (row["mnemonic"], re.sub(r"\s", "", row["operands"]))
        unsigned = bool(re.search(r"\.[BHW]?U$", row["mnemonic"]))
        model = SPECIAL.get(row["mnemonic"]) or translate(
            texts.get(key, ["?"]), unsigned
        )
        if not model:
            print(f"{operation.name}: no model")
            failures += 1
            continue
        operands = [x.strip() for x in row["operands"].split(",")][1:]
        jobs.append((operation.name, operation, operands, model))
    total = tested = 0
    with concurrent.futures.ThreadPoolExecutor(o.jobs) as pool:
        for count, message in pool.map(lambda j: check(*j, o), jobs):
            total += count
            tested += count != 0
            if message:
                failures += 1
                print(message, flush=True)
    print(f"builtins tested {tested}, results {total}, failures {failures}")
    print(f"builtins that QEMU does not implement: {len(jobs) - tested}")
    return failures != 0


if __name__ == "__main__":
    sys.exit(main())
