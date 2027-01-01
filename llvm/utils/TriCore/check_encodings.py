#!/usr/bin/env python3
#
# Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
# See https://llvm.org/LICENSE.txt for license information.
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""Check the TriCore assembler and disassembler against the inventory.

For random words of every encoding form:

  1. llvm-mc must decode the word as the mnemonic of the inventory.
  2. Assembling the printed text again must give the same word (TC-MC-005).
     Some instructions have two encodings with the same length and text, for
     example "ld.w %d15, [%a15]4". The other encoding counts as an alias.
  3. With --gnu, the GNU tools must print the same text. They are run as a
     black box and are an independent check, because the encodings do not come
     from them (TC-QLF-001).

    check_encodings.py --llvm-bin build/bin TriCoreInventory.csv
                       [--gnu build/gnu-oracle] [--count 12] [--seed 162]

With --gnu --mark, the status column becomes VERIFIED for the forms on which the
manual and GNU agree in every word, and MANUAL for the others. Run it after
extract_isa.py, which writes MANUAL only.

With --write-tests, the checked words become the regression tests all-forms.s
and all-forms.txt. Nothing is written if a check fails.

Reference: plans/20270101_020043_tricore-llvm-backend.md, "MC: emitter, printer,
parser, disassembler, fixups, ELF writer".
"""

import argparse
import csv
import os
import random
import re
import subprocess
import sys
import tempfile


def random_word(row, rng):
    word = int(row["value"], 16)
    pairs = set(re.findall(r"[EP]\[([abcd])\]", row["operands"]))
    for field in row["fields"].split():
        name, pos, width = re.fullmatch(r"(.+)@(\d+):(\d+)", field).groups()
        value = rng.getrandbits(int(width))
        if name in pairs:
            value &= ~1
        if name == "n" and row["format"] in ("RR1", "RRR1"):
            value &= 1
        word |= value << int(pos)
    return word


def run(args, **kwargs):
    r = subprocess.run(args, capture_output=True, text=True, **kwargs)
    if r.returncode:
        sys.exit("%s failed:\n%s" % (os.path.basename(args[0]), r.stderr[:2000]))
    return r.stdout


def normalize(text):
    """Remove the differences in style between the two disassemblers."""
    text = re.sub(r"<[^>]*>|#.*", "", text).strip()
    text = re.sub(r"\b0x([0-9a-f]+)", lambda m: str(int(m[1], 16)), text)
    text = re.sub(r"\$(\d+) \(unknown SFR\)", r"\1", text)
    text = re.sub(r"^crc32 ", "crc32b.w ", text)
    text = re.sub(r"\s*,\s*", ",", re.sub(r"\s+", " ", text))
    # GNU prints the nine bits of SHUFFLE as a signed number.
    text = re.sub(r"^(shuffle .*,)(-\d+)$",
                  lambda m: m[1] + str(int(m[2]) & 0x1FF), text)
    # "[%a2]0" and "[%a2]" are the same address.
    return re.sub(r"(\[%\w+\])0(?=,|$)", r"\1", text)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("inventory")
    parser.add_argument("--llvm-bin", required=True)
    parser.add_argument("--gnu")
    parser.add_argument("--count", type=int, default=12)
    parser.add_argument("--write-tests", metavar="DIR",
                        help="write the lit tests below DIR (use --count 1)")
    parser.add_argument("--mark", action="store_true",
                        help="with --gnu, set the evidence status of each form")
    parser.add_argument("--seed", type=int, default=162)
    args = parser.parse_args()
    rng = random.Random(args.seed)
    rows = list(csv.DictReader(open(args.inventory, newline="")))
    mc = [os.path.join(args.llvm_bin, "llvm-mc"), "-triple=tricore", "-mcpu=tc162p"]

    cases = [(r, random_word(r, rng)) for r in rows for _ in range(args.count)]
    def spell(row, word):
        size = int(row["size"]) // 8
        return " ".join("0x%02x" % b for b in word.to_bytes(size, "little"))

    with tempfile.TemporaryDirectory() as tmp:
        raw = os.path.join(tmp, "in.txt")
        open(raw, "w").write("".join(spell(r, w) + "\n" for r, w in cases))
        text = run(mc + ["-disassemble", "-M", "explicit-width", raw])
        lines = [x for x in text.split("\n") if ".code" in x]
        if len(lines) != len(cases):
            sys.exit("decoded %d of %d words" % (len(lines), len(cases)))

        asm = os.path.join(tmp, "out.s")
        # Each instruction gets its own label-free line; ".+N" is then exact.
        open(asm, "w").write("\n".join(lines) + "\n")
        obj = os.path.join(tmp, "out.o")
        run(mc + ["-filetype=obj", asm, "-o", obj])
        dump = run([os.path.join(args.llvm_bin, "llvm-objdump"), "-d", "-z", obj])
        code = re.findall(r"^\s*([0-9a-f]+):((?: [0-9a-f]{2})+)\s*(.*)$", dump, re.M)
        if len(code) != len(cases):
            sys.exit("assembled %d of %d words" % (len(code), len(cases)))

        gnu = {}
        if args.gnu:
            src = os.path.join(tmp, "gnu.s")
            directive = {16: ".hword 0x%x\n", 32: ".word 0x%x\n"}
            open(src, "w").write(
                "".join(directive[int(r["size"])] % w for r, w in cases))
            gobj = os.path.join(tmp, "gnu.o")
            run([os.path.join(args.gnu, "gas/as-new"), "-mtc162", src, "-o", gobj])
            text = run([os.path.join(args.gnu, "binutils/objdump"), "-d", "-z", gobj])
            for m in re.finditer(r"^\s*([0-9a-f]+):\t[0-9a-f ]+\t(.*)$", text, re.M):
                gnu[int(m[1], 16)] = m[2]

    # Decode what the assembler produced, to tell an alias from an error.
    words = "".join(" ".join("0x" + b for b in d.split()) + "\n" for _, d, _ in code)
    again = run(mc + ["-disassemble", "-M", "explicit-width"], input=words)
    again = [x for x in again.split("\n") if ".code" in x]

    names = mismatch = differ = aliases = 0
    seen = set()
    disputed = set()
    for (row, word), line, (addr, data, shown), back in zip(
            cases, lines, code, again):
        body = line.split(";", 1)[1].strip()
        if body.split()[0] != row["mnemonic"].lower():
            names += 1
            print("%s: decoded as %s" % (row["id"], body))
        got = int.from_bytes(bytes.fromhex(data), "little")
        if got != word and back == line:
            aliases += 1
        elif got != word:
            mismatch += 1
            if row["id"] not in seen:
                print("%s: 0x%x -> %s -> 0x%x" % (row["id"], word, body, got))
            seen.add(row["id"])
        if args.gnu:
            ours, theirs = normalize(shown), normalize(gnu.get(int(addr, 16), ""))
            if ours != theirs:
                differ += 1
                disputed.add(row["id"])
                if (row["id"], "gnu") not in seen:
                    print("%s: LLVM '%s', GNU '%s'" % (row["id"], ours, theirs))
                seen.add((row["id"], "gnu"))
    print("%d forms, %d words: %d wrong names, %d round-trip errors, "
          "%d aliases%s" % (
        len(rows), len(cases), names, mismatch, aliases,
        ", %d differences from GNU" % differ if args.gnu else ""))
    if names or mismatch:
        return 1
    if args.mark:
        if not args.gnu:
            sys.exit("--mark needs --gnu")
        for row in rows:
            row["status"] = "MANUAL" if row["id"] in disputed else "VERIFIED"
        with open(args.inventory, "w", newline="") as out:
            w = csv.DictWriter(out, list(rows[0]), lineterminator="\n")
            w.writeheader()
            w.writerows(rows)
    if args.write_tests:
        write_tests(args.write_tests, cases, lines, again, spell)
    return 0


def write_tests(root, cases, lines, again, spell):
    note = ("%s One word of every encoding form in TriCoreInventory.csv.\n"
            "%s Generated by llvm/utils/TriCore/check_encodings.py --write-tests.\n\n")
    asm = note % ("##", "##")
    asm += ("# RUN: llvm-mc -triple=tricore -mcpu=tc162p -show-encoding %s \\\n"
            "# RUN:   | FileCheck %s\n\n")
    dis = note % ("#", "#")
    dis += ("# RUN: llvm-mc -triple=tricore -mcpu=tc162p -disassemble %s \\\n"
            "# RUN:   | FileCheck --match-full-lines --strict-whitespace %s\n")
    for (row, word), line, back in zip(cases, lines, again):
        width, body = line.strip().split(";", 1)
        dis += "\n#      CHECK:%s\n%s\n" % (body, spell(row, word))
        # An alias assembles to the other encoding.
        # A branch to ".+N" has a fixup here. The object file tests cover it.
        if ".+" in body or re.search(r"\.-\d", body) or line_is_alias(row, word, body):
            continue
        asm += "%s\n%s\n# CHECK: encoding: [%s]\n" % (
            width, body.strip(), spell(row, word).replace(" ", ","))
    open(os.path.join(root, "TriCore", "all-forms.s"), "w").write(asm)
    open(os.path.join(root, "Disassembler", "TriCore", "all-forms.txt"), "w").write(dis)


def line_is_alias(row, word, body):
    """True for a 16-bit form of D15 or A15 that two encodings can express."""
    return row["size"] == "16" and len(re.findall(r"%(?:d15|a15|sp)\b", body)) > 1


if __name__ == "__main__":
    sys.exit(main())
