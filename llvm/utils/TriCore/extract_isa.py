#!/usr/bin/env python3
#
# Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
# See https://llvm.org/LICENSE.txt for license information.
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""Extract the TriCore instruction inventory from the architecture manual.

Input is the text of "TriCore TC1.6.2 core architecture manual - Instruction
Set (Volume 2 of 2)", V1.2.2, made with:

    pdftotext -layout infineon-aurix-architecture-vol2-usermanual-en.pdf v2.txt

Output is a CSV file with one row per encoding form. The script fails if a
form has no encoding diagram, if a field does not fit its format, or if two
encodings overlap.

Reference: plans/20270101_020043_tricore-llvm-backend.md, "Instruction
inventory with evidence status"; TC-ISA-004, TC-ISA-005, TC-ISA-009.
"""

import csv
import re
import sys

# Field layout of each opcode format, most significant field first.
# Reference: volume 2, 1.2.1 Table 5 and 1.2.2 Table 6.
FORMATS = {
    "ABS": "off18[9:6]:4 op2:2 off18[13:10]:4 off18[5:0]:6 off18[17:14]:4 a:4 op1:8",
    "ABSB": "off18[9:6]:4 op2:2 off18[13:10]:4 off18[5:0]:6 off18[17:14]:4 b:1 bpos3:3 op1:8",
    "B": "disp24[15:0]:16 disp24[23:16]:8 op1:8",
    "BIT": "c:4 pos2:5 op2:2 pos1:5 b:4 a:4 op1:8",
    "BO": "off10[9:6]:4 op2:6 off10[5:0]:6 b:4 a:4 op1:8",
    "BOL": "off16[9:6]:4 off16[15:10]:6 off16[5:0]:6 b:4 a:4 op1:8",
    "BRC": "op2:1 disp15:15 const4:4 a:4 op1:8",
    "BRN": "op2:1 disp15:15 n[3:0]:4 a:4 n[4]:1 op1:7",
    "BRR": "op2:1 disp15:15 b:4 a:4 op1:8",
    "RC": "c:4 op2:7 const9:9 a:4 op1:8",
    "RCPW": "c:4 pos:5 op2:2 width:5 const4:4 a:4 op1:8",
    "RCR": "c:4 d:4 op2:3 const9:9 a:4 op1:8",
    "RCRR": "c:4 d:4 op2:3 -:5 const4:4 a:4 op1:8",
    "RCRW": "c:4 d:4 op2:3 width:5 const4:4 a:4 op1:8",
    "RLC": "c:4 const16:16 a:4 op1:8",
    "RR": "c:4 op2:8 -:2 n:2 b:4 a:4 op1:8",
    "RR1": "c:4 op2:10 n:2 b:4 a:4 op1:8",
    "RR2": "c:4 op2:12 b:4 a:4 op1:8",
    "RRPW": "c:4 pos:5 op2:2 width:5 b:4 a:4 op1:8",
    "RRR": "c:4 d:4 op2:4 -:2 n:2 b:4 a:4 op1:8",
    "RRR1": "c:4 d:4 op2:6 n:2 b:4 a:4 op1:8",
    "RRR2": "c:4 d:4 op2:8 b:4 a:4 op1:8",
    "RRRR": "c:4 d:4 op2:3 -:5 b:4 a:4 op1:8",
    "RRRW": "c:4 d:4 op2:3 width:5 b:4 a:4 op1:8",
    "SYS": "-:4 op2:6 -:10 a:4 op1:8",
    "SB": "disp8:8 op1:8",
    "SBC": "const4:4 disp4:4 op1:8",
    "SBR": "b:4 disp4:4 op1:8",
    "SBRN": "n:4 disp4:4 op1:8",
    "SC": "const8:8 op1:8",
    "SLR": "b:4 c:4 op1:8",
    "SLRO": "off4:4 c:4 op1:8",
    "SR": "op2:4 a:4 op1:8",
    "SRC": "const4:4 a:4 op1:8",
    "SRO": "b:4 off4:4 op1:8",
    "SRR": "b:4 a:4 op1:8",
    "SRRS": "b:4 a:4 n:2 op1:6",
    "SSR": "b:4 a:4 op1:8",
    "SSRO": "off4:4 a:4 op1:8",
}

COLUMNS = [
    "id", "mnemonic", "operands", "format", "mode", "size", "mask", "value",
    "fields", "immediates", "defs", "uses", "memory", "flags_read",
    "flags_written", "privilege", "unit", "page", "status",
]

SYNTAX = re.compile(
    r"^([A-Z][A-Z0-9_.]*)\s*(.*?)\s*\((%s)\)\s*(\(.*\))?\s*$" % "|".join(FORMATS)
)
DIAGRAM = re.compile(r"^\s*(31|15)\s+\d+.*\b0\s*$")
FURNITURE = re.compile(
    r"\s*2020-01-15\s*$|TriCoreTM TC1\.6\.2 core arch"
    r"|32-bit Unified Processor Core\s*$|Instruction Set\s*$"
)
PAGE = re.compile(r"\s*User Manual \(Volume 2\)\s+(\S+)\s+V1\.2\.2")
FLAG = re.compile(r"^(C|V|SV|AV|SAV|FS|FI|FV|FZ|FU|FX)\s{2,}(.*)")

MODES = [
    ("post", "POST"), ("pre", "PRE"), ("circ", "CIRC"), ("bit", "BREV"),
    ("base + short", "OFF"), ("base + long", "LOFF"), ("abs", "ABS"),
]

# The operation text of these names D[c] as a source in a comparison or in a
# comment, but the result does not depend on its old value.
NOT_READ = {"QSEED.F": "c", "UTOF": "c", "DIV.F": "c", "FTOHP": "c"}

# Typing errors in the operation text, by mnemonic and mode.
CORRECTIONS = {
    ("LD.D", "CIRC"): ("EA = {M(", "E[a] = {M("),
    ("LD.HU", "CIRC"): ("zero_ext(EA, halfword)", "zero_ext(M(EA0, halfword))"),
}

PRIVILEGE = re.compile(r"only be executed in the following modes: ([^.]*)\.")


def load(path):
    """Return (page, line) pairs without page headers and footers."""
    out, pending = [], []
    for line in open(path, encoding="utf-8").read().replace("\f", "\n").split("\n"):
        m = PAGE.match(line)
        if m:
            out += [(m[1], x) for x in pending]
            pending = []
        elif not FURNITURE.match(line):
            pending.append(line)
    return out + [("end", x) for x in pending]


def addressing_mode(text, fmt, operands):
    text = text.strip("() ").lower()
    for key, name in MODES:
        if text.startswith(key):
            return name
    # A few forms have no mode in the heading. Only the bit-reverse mode has a
    # register pair and no offset.
    if fmt == "BO":
        return "BREV" if "off10" not in operands else "OFF"
    return ""


def immediate(name, width, fmt, mnemonic, rtl):
    """Return sign, scale and bias of an immediate operand."""
    rtl = re.sub(r"\s", "", rtl)
    if name == "disp24":
        absolute = mnemonic in ("CALLA", "FCALLA", "JA", "JLA")
        return "abs24" if absolute else "s*2"
    if name in ("disp15", "disp8"):
        return "s*2"
    if name == "disp4":
        if mnemonic == "LOOP":
            return "u*2-32"
        return "u*2+32" if "zero_ext(disp4+16)" in rtl else "u*2"
    if name == "off18":
        return "abs18h" if mnemonic == "LHA" else "abs18"
    if name in ("off10", "off16"):
        return "s"
    if name == "off4":
        m = re.search(r"zero_ext\((?:(\d)\*)?off4\)", rtl)
        return "u*%s" % m[1] if m[1] else "u"
    if name == "const8":
        return "u*4" if "zero_ext(4*const8)" in rtl else "u"
    if name in ("const9", "const4", "const16"):
        if mnemonic in ("SH", "SHA", "SHAS", "SH.H", "SHA.H"):
            return "s"
        signed = "sign_ext(" + name in rtl
        if signed and "zero_ext(" + name in rtl:
            sys.exit("%s %s: unclear sign of %s" % (mnemonic, fmt, name))
        return "s" if signed else "u"
    return "u"


def registers(rtl, operands, mnemonic):
    """Return the registers that the operation writes and reads.

    A register operand is named with its class in the syntax, for example Ea.
    Every other register is a fixed one, for example A11.
    """
    kind = {m[2]: m[1] for m in re.finditer(r"([ADEP])\[(\w+)\]", operands)}
    written, read = set(), set()
    pattern = re.compile(r"\b([ADEP])\[(\w+)(?:\s*\+\s*1)?\]")
    name = lambda m: kind.get(m[2], m[1]) + m[2]
    for m in pattern.finditer(rtl):
        target = re.match(r"\s*(\[[^\]]*\])?\s*=(?!=)", rtl[m.end():])
        (written if target else read).add(name(m))
    # {D[a+1], D[a]} = ... writes more than one register.
    for m in re.finditer(r"\{([^{}]*)\}\s*=(?!=)", rtl):
        for x in pattern.finditer(m[1]):
            written.add(name(x))
    # A letter that is no operand comes from a typing error in the manual.
    for regs in (written, read):
        for x in [x for x in regs if x[1:] in "abcd" and x[1:] not in kind]:
            regs.discard(x)
    for x in NOT_READ.get(mnemonic, ""):
        read.discard(kind[x] + x)
    # Some texts describe a source in words. An operand that is not written
    # must be a source.
    for number, letter in kind.items():
        if letter + number not in written:
            read.add(letter + number)
    return sorted(written), sorted(read)


def main():
    if len(sys.argv) != 3:
        sys.exit("usage: extract_isa.py <volume-2.txt> <inventory.csv>")
    lines = load(sys.argv[1])
    heads = [i for i, (_, x) in enumerate(lines) if SYNTAX.match(x)]
    fpu = max(i for i, (_, x) in enumerate(lines) if re.match(r"3\.2\s+FPU", x))
    forms, flags_at, modes_at = [], [], []

    # The status flags and the privilege apply to all forms of an entry. They
    # come after the forms, the privilege note comes before them.
    for i, (_, x) in enumerate(lines):
        # Each list starts with C, or with FS for the floating-point unit.
        if re.match(r"(C|FS)\s{2,}\S", x):
            read, written = [], []
            for _, y in lines[i : i + 45]:
                if re.match(r"\s*(Examples|See Also)\b", y):
                    break
                m = FLAG.match(y)
                if not m:
                    continue
                if re.search(r"\bread\b", m[2], re.I):
                    read.append(m[1])
                if not re.search(r"not (set|changed)", m[2], re.I):
                    written.append(m[1])
            flags_at.append((i, read, written))
        m = PRIVILEGE.search(x)
        if m:
            modes_at.append((i, m[1]))

    for q, i in enumerate(heads):
        page, text = lines[i]
        m = SYNTAX.match(text)
        mnemonic, fmt = m[1], m[3]
        # Two headings have a misplaced comma: "D[a,]" and "D[b],".
        operands = re.sub(r"\[(\w),\]", r"[\1],", m[2]).rstrip(", ")
        end = heads[q + 1] if q + 1 < len(heads) else i + 60
        rows = [x for _, x in lines[i + 1 : end] if x.strip()]
        at = next((n for n, x in enumerate(rows[:5]) if DIAGRAM.match(x)), None)
        if at is None:
            sys.exit("%s %s (page %s): no diagram" % (mnemonic, operands, page))
        tokens = rows[at + 1].split()
        rtl = []
        for x in rows[at + 2 :]:
            if re.match(r"\s*(Status Flags|Examples|See Also)|(C|FS)\s{2,}\S", x):
                break
            rtl.append(re.sub(r"//.*", "", x).strip())
        rtl = " ".join(rtl)

        slots = [s.rsplit(":", 1) for s in FORMATS[fmt].split()]
        if len(tokens) != len(slots):
            sys.exit("%s %s: %s does not fit %s" % (mnemonic, operands, tokens, fmt))
        size = sum(int(w) for _, w in slots)
        pos, mask, value, fields = size, 0, 0, []
        for token, (name, width) in zip(tokens, slots):
            width = int(width)
            pos -= width
            ones = (1 << width) - 1
            if re.fullmatch(r"[0-9A-F]+H", token):
                if int(token[:-1], 16) > ones:
                    sys.exit("%s %s: %s too wide" % (mnemonic, operands, token))
                mask |= ones << pos
                value |= int(token[:-1], 16) << pos
            elif token == "-":
                mask |= ones << pos
            elif token == name or (token in "abcd" and name in "abcd"):
                fields.append("%s@%d:%d" % (token, pos, width))
            else:
                sys.exit("%s %s: %s in field %s" % (mnemonic, operands, token, name))

        mode = addressing_mode(m[4] or "", fmt, operands)
        names = {}
        for f in fields:
            n = re.sub(r"\[.*|@.*", "", f)
            names[n] = names.get(n, 0) + int(f.rsplit(":", 1)[1])
        imms = [
            "%s=%s%s" % (n, immediate(n, w, fmt, mnemonic, rtl), ":%d" % w)
            for n, w in names.items()
            if n not in ("a", "b", "c", "d") or (fmt == "ABSB" and n == "b")
        ]
        if (mnemonic, mode) in CORRECTIONS:
            wrong, right = CORRECTIONS[mnemonic, mode]
            if wrong not in rtl:
                sys.exit("%s: correction does not apply" % mnemonic)
            rtl = rtl.replace(wrong, right)
        writes, reads = registers(rtl, operands, mnemonic)
        load_ = bool(re.search(r"=\s*[^;]*\bM\(", rtl))
        store = bool(re.search(r"\bM\([^;=]*\)\s*(\[[^\]]*\])?\s*=(?!=)", rtl))
        forms.append({
            "mnemonic": mnemonic,
            "operands": operands,
            "format": fmt,
            "mode": mode,
            "size": size,
            "mask": mask,
            "value": value,
            "fields": " ".join(fields),
            "immediates": " ".join(imms),
            "defs": " ".join(writes),
            "uses": " ".join(reads),
            "memory": "r" * load_ + "w" * store,
            "unit": "FPU" if i > fpu else "CPU",
            "page": page,
            "_at": i,
            "_carry": bool(re.search(r"PSW\.C\b(?!\s*=)", rtl)),
            "_bias": next((x for x in imms if "+32" in x), ""),
            "status": "MANUAL",
        })

    for f in forms:
        after = next((x for x in flags_at if x[0] > f["_at"]), (0, [], []))
        if f["_carry"] and "C" not in after[1]:
            after = (after[0], ["C"] + after[1], after[2])
        f["flags_read"] = " ".join(after[1])
        f["flags_written"] = " ".join(after[2])
        # The note belongs to the entry whose forms follow it directly.
        before = [x for x in flags_at if x[0] < f["_at"]]
        start = before[-1][0] if before else 0
        note = [x[1] for x in modes_at if start < x[0] < f["_at"] + 30]
        f["privilege"] = note[-1] if note else ""

    # Identifiers: mnemonic, format, mode, then operand kinds where needed.
    def kinds(f):
        out = []
        for t in re.split(r",\s*", f["operands"]):
            r = re.fullmatch(r"([ADEP])\[(\w+)\]\s*([LU]*)", t)
            out.append(r[1] + (r[2] if r[2].isdigit() else "") + r[3] if r else "i")
        return "".join(out) + ("16" if f["_bias"] else "")

    for f in forms:
        mode = "" if f["mode"] in ("", "ABS", "LOFF", "OFF") else "_" + f["mode"]
        f["id"] = f["mnemonic"].replace(".", "_") + "_" + f["format"] + mode
    count = {}
    for f in forms:
        count[f["id"]] = count.get(f["id"], 0) + 1
    for f in forms:
        if count[f["id"]] > 1:
            f["id"] += "_" + kinds(f)
    ids = [f["id"] for f in forms]
    twice = sorted({x for x in ids if ids.count(x) > 1})
    if twice:
        sys.exit("identifiers used twice: " + " ".join(twice))

    for n, f in enumerate(forms):
        for g in forms[n + 1 :]:
            common = f["mask"] & g["mask"]
            if f["size"] == g["size"] and not (f["value"] ^ g["value"]) & common:
                sys.exit("overlap: %s and %s" % (f["id"], g["id"]))

    forms.sort(key=lambda f: (f["mnemonic"], f["size"], f["format"], f["id"]))
    with open(sys.argv[2], "w", newline="") as out:
        w = csv.DictWriter(out, COLUMNS, extrasaction="ignore", lineterminator="\n")
        w.writeheader()
        for f in forms:
            digits = f["size"] // 4
            f["mask"] = "0x%0*x" % (digits, f["mask"])
            f["value"] = "0x%0*x" % (digits, f["value"])
            w.writerow(f)
    print("%d forms, %d mnemonics" % (len(forms), len({f["mnemonic"] for f in forms})))


if __name__ == "__main__":
    main()
