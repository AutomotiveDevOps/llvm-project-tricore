# Purpose: Convert the TC1.6.2 SRS markdown into StrictDoc requirement documents.
# Rationale: The SRS tables and shall/must sentences must become UID-stable nodes without inventing missing ISA or ABI facts.
# Assumptions: plans/00_LLVM_TriCore_TC162_SRS.md is the originating specification and line numbers stay stable after the tracking commit.
# Constraints: Write one document per invocation so each generated file can be committed on its own.
# Reference: plans/20270101_011646_strictdoc-linked-requirements.md
# Reference: plans/00_LLVM_TriCore_TC162_SRS.md:96
"""Generate StrictDoc sources from the TC1.6.2 SRS."""

from __future__ import annotations

import argparse
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRS_PATH = ROOT / "plans" / "00_LLVM_TriCore_TC162_SRS.md"
OUT_DIR = ROOT / "reqs" / "sss"
SRS_REL = "plans/00_LLVM_TriCore_TC162_SRS.md"

FAMILIES = [
    "SYS",
    "SEL",
    "DEV",
    "ISA",
    "MC",
    "IR",
    "ABI",
    "CG",
    "EXT",
    "OPT",
    "ELF",
    "LD",
    "RT",
    "CXX",
    "DBG",
    "QA",
    "HW",
    "CM",
]

FAMILY_TITLES = {
    "SYS": "Required states and modes",
    "SEL": "Target naming, configuration and external interfaces",
    "DEV": "Device support inventory",
    "ISA": "Architectural model and instruction inventory",
    "MC": "Machine code layer, assembler and disassembler",
    "IR": "LLVM IR, Clang frontend and data layout",
    "ABI": "Calling convention, EABI and CSA management",
    "CG": "Code generation, arithmetic and register allocation",
    "EXT": "Floating point, DSP, atomic operations and system instructions",
    "OPT": "Scheduling, code size and device errata",
    "ELF": "ELF object format and binary utilities",
    "LD": "Native LLD linking",
    "RT": "Compiler runtime support",
    "CXX": "Freestanding C++ support",
    "DBG": "Debug information, diagnostics and tooling",
    "QA": "Computer resource, portability and quality requirements",
    "HW": "Hardware verification and integration",
    "CM": "Documentation, provenance, configuration management and qualification boundary",
}

FAMILY_ATS = {
    "SYS": ["ATS-00", "ATS-12"],
    "SEL": ["ATS-01", "ATS-07"],
    "DEV": ["ATS-00", "ATS-01", "ATS-09"],
    "ISA": ["ATS-00", "ATS-02"],
    "MC": ["ATS-02", "ATS-03", "ATS-10"],
    "IR": ["ATS-04"],
    "ABI": ["ATS-00", "ATS-05", "ATS-11"],
    "CG": ["ATS-04"],
    "EXT": ["ATS-06", "ATS-11"],
    "OPT": ["ATS-09"],
    "ELF": ["ATS-03", "ATS-07"],
    "LD": ["ATS-07"],
    "RT": ["ATS-06", "ATS-08"],
    "CXX": ["ATS-08"],
    "DBG": ["ATS-08"],
    "QA": ["ATS-10"],
    "HW": ["ATS-05", "ATS-11"],
    "CM": ["ATS-00", "ATS-12"],
}

NAME_PARENTS = {
    1: ["TC-SEL-001", "TC-SEL-002"],
    2: ["TC-SEL-002"],
    3: ["TC-SEL-004"],
    4: ["TC-SEL-004"],
    5: ["TC-SEL-005"],
    6: ["TC-SEL-005"],
    7: ["TC-SEL-009"],
    8: ["TC-SEL-007"],
    9: ["TC-SEL-013"],
    10: ["TC-SEL-009"],
}

SUPPORT_DOCS = [
    "FAM",
    "ATS",
    "REF",
    "DEC",
    "GATE",
    "NAME",
    "DFAM",
    "MX",
    "MET",
    "QLF",
    "NAR",
]

TC_DOCS = [f"TC-{fam}" for fam in FAMILIES]


def source(line: int) -> str:
    return f"{SRS_REL}:{line}"


def plain(text: str) -> str:
    return re.sub(r"\[([^\]]+)\]\([^)]+\)", r"\1", text)


def short_title(text: str, limit: int = 120) -> str:
    cleaned = plain(text).strip()
    if len(cleaned) <= limit:
        return cleaned
    return cleaned[: limit - 3].rstrip() + "..."


def expand_refs(text: str) -> list[str]:
    found: list[str] = []
    for match in re.finditer(r"R(\d{2})(?:-R(\d{2}))?", text):
        start = int(match.group(1))
        end = int(match.group(2) or match.group(1))
        for number in range(start, end + 1):
            uid = f"R{number:02d}"
            if uid not in found:
                found.append(uid)
    return found


def cited_tc_ids(text: str, self_uid: str | None = None) -> list[str]:
    found: list[str] = []
    for uid in re.findall(r"TC-[A-Z]+-\d{3}", text):
        if uid != self_uid and uid not in found:
            found.append(uid)
    return found


def split_row(line: str) -> list[str]:
    parts = [part.strip() for part in line.strip().strip("|").split("|")]
    return parts


def field_block(name: str, value: str) -> str:
    text = value.strip()
    if not text:
        return ""
    if "\n" in text or text.startswith(">>>") or len(text) > 120:
        return f"{name}: >>>\n{text}\n<<<\n"
    return f"{name}: {text}\n"


def requirement(
    uid: str,
    title: str,
    statement: str,
    line: int,
    *,
    gate: str = "",
    method: str = "",
    acceptance: str = "",
    af_uid: str = "",
    reference: str = "",
    rationale: str = "",
    comment: str = "",
    parents: list[str] | None = None,
) -> str:
    chunks = [
        "[REQUIREMENT]\n",
        f"UID: {uid}\n",
        "STATUS: Proposed\n",
        f"TITLE: {plain(title).replace(chr(10), ' ').strip()}\n",
        field_block("STATEMENT", statement),
        field_block("RATIONALE", rationale),
        field_block("COMMENT", comment),
        field_block("GATE", gate),
        field_block("METHOD", method),
        field_block("ACCEPTANCE_FACTOR", acceptance),
        field_block("AF_UID", af_uid),
        field_block("REFERENCE", reference),
        f"SOURCE: {source(line)}\n",
    ]
    unique_parents: list[str] = []
    for parent in parents or []:
        if parent and parent != uid and parent not in unique_parents:
            unique_parents.append(parent)
    if unique_parents:
        chunks.append("RELATIONS:\n")
        for parent in unique_parents:
            chunks.append("- TYPE: Parent\n")
            chunks.append(f"  VALUE: {parent}\n")
    chunks.append("\n")
    return "".join(chunks)


def document_header(title: str, uid: str) -> str:
    return (
        "[DOCUMENT]\n"
        f"TITLE: {title}\n"
        f"UID: {uid}\n"
        "VERSION: 0.1.0\n"
        "DATE: 2027-01-01\n"
        "OPTIONS:\n"
        "  MARKUP: Markdown\n"
        "\n"
        "[GRAMMAR]\n"
        "IMPORT_FROM_FILE: grammar.sgra\n"
        "\n"
    )


class Srs:
    def __init__(self, path: Path) -> None:
        self.lines = path.read_text(encoding="utf-8").splitlines()

    def line(self, number: int) -> str:
        return self.lines[number - 1]


def parse_tc_rows(srs: Srs) -> list[dict[str, str | int]]:
    rows: list[dict[str, str | int]] = []
    pattern = re.compile(r"^\| (TC-[A-Z]+-\d{3}) \|")
    for index, line in enumerate(srs.lines, start=1):
        if not pattern.match(line):
            continue
        cells = split_row(line)
        rows.append(
            {
                "uid": cells[0],
                "gate": cells[1],
                "statement": cells[2],
                "acceptance": cells[3],
                "method": cells[4],
                "reference": cells[5],
                "line": index,
            }
        )
    return rows


def parse_table_after(srs: Srs, header_line: int, stop_blank: bool = True) -> list[tuple[int, list[str]]]:
    rows: list[tuple[int, list[str]]] = []
    started = False
    for index in range(header_line, len(srs.lines) + 1):
        line = srs.line(index)
        if line.startswith("|") and "---" not in line:
            if not started:
                started = True
                continue
            rows.append((index, split_row(line)))
            continue
        if started and (not line.strip() if stop_blank else not line.startswith("|")):
            break
    return rows


def sentence_obligations(srs: Srs) -> list[tuple[int, str]]:
    skip_prefixes = ("|", "#", "```")
    found: list[tuple[int, str]] = []
    in_code = False
    for index, line in enumerate(srs.lines, start=1):
        stripped = line.strip()
        if stripped.startswith("```"):
            in_code = not in_code
            continue
        if stripped.startswith("- "):
            stripped = stripped[2:].strip()
        if in_code or not stripped or stripped.startswith(skip_prefixes):
            continue
        if stripped.startswith("requirement_id:") or stripped.startswith("acceptance_factor"):
            continue
        pieces = re.split(r"(?<=[.])\s+", stripped)
        for piece in pieces:
            lower = piece.lower()
            if re.search(r"\bshall not\b|\bshall\b|\bmust not\b|\bmust\b|\bmay not\b", lower):
                if "denotes a mandatory requirement" in lower:
                    continue
                found.append((index, piece.strip()))
    return found


def build_fam(srs: Srs) -> str:
    family_lines = {
        "SYS": 97,
        "SEL": 110,
        "DEV": 163,
        "ISA": 190,
        "MC": 206,
        "IR": 224,
        "ABI": 239,
        "CG": 265,
        "EXT": 288,
        "OPT": 306,
        "ELF": 320,
        "LD": 335,
        "RT": 352,
        "CXX": 352,
        "DBG": 368,
        "QA": 379,
        "HW": 395,
        "CM": 414,
    }
    body = [document_header("Requirement families", "DOC-FAM")]
    for fam in FAMILIES:
        parents = FAMILY_ATS[fam][:]
        body.append(
            requirement(
                f"TC-FAM-{fam}",
                FAMILY_TITLES[fam],
                f"The {fam} requirement family shall satisfy every {fam} software requirement in this baseline.",
                family_lines[fam],
                parents=parents,
                rationale="Family nodes provide the Parent target for each TC-* requirement.",
            )
        )
    return "".join(body)


def build_ref(srs: Srs) -> str:
    body = [document_header("Referenced documents", "DOC-REF")]
    for line, cells in parse_table_after(srs, 70):
        uid = cells[0]
        body.append(
            requirement(
                uid,
                short_title(cells[1]),
                f"The project shall use {uid} as a referenced source: {plain(cells[1])}",
                line,
                acceptance=cells[2],
                reference=uid,
                comment=cells[2],
            )
        )
    return "".join(body)


def build_ats(srs: Srs) -> str:
    body = [document_header("Acceptance test suites", "DOC-ATS")]
    for line, cells in parse_table_after(srs, 450):
        families = [item.strip() for item in cells[2].split(",")]
        parents = [f"TC-FAM-{fam}" for fam in families]
        for gate in re.findall(r"G[0-5]", cells[3]):
            parents.append(f"TC-GATE-{gate}")
        body.append(
            requirement(
                cells[0],
                cells[1],
                f"Acceptance suite {cells[0]} shall verify {cells[1]}.",
                line,
                gate=cells[3],
                acceptance=f"Primary requirement families: {cells[2]}. Required gate: {cells[3]}.",
                parents=parents,
            )
        )
    return "".join(body)


def build_dec(srs: Srs) -> str:
    body = [document_header("Open decisions and acquisition blockers", "DOC-DEC")]
    for line, cells in parse_table_after(srs, 660):
        parents = [f"TC-GATE-{gate}" for gate in re.findall(r"G[0-5]", cells[3])]
        body.append(
            requirement(
                cells[0],
                cells[1],
                f"The project shall resolve {cells[0]} ({cells[1]}): {cells[2]}",
                line,
                gate=cells[3],
                acceptance=cells[2],
                parents=parents,
            )
        )
    return "".join(body)


def build_gate(srs: Srs) -> str:
    body = [document_header("Release gates", "DOC-GATE")]
    for line, cells in parse_table_after(srs, 521):
        gate = cells[0].split(":", 1)[0]
        body.append(
            requirement(
                f"TC-GATE-{gate}",
                cells[0],
                f"Gate {gate} shall exit only when: {cells[1]}",
                line,
                gate=gate,
                acceptance=cells[1],
            )
        )
    return "".join(body)


def build_name(srs: Srs) -> str:
    body = [document_header("Public naming contract", "DOC-NAME")]
    rows = parse_table_after(srs, 116)
    for offset, (line, cells) in enumerate(rows, start=1):
        body.append(
            requirement(
                f"TC-NAME-{offset:03d}",
                short_title(cells[0]),
                f"The target naming contract shall treat {cells[0]} as {cells[1]}, resolving to {cells[2]}.",
                line,
                acceptance=cells[2],
                parents=NAME_PARENTS[offset] + ["TC-FAM-SEL"],
                reference="R20",
            )
        )
    return "".join(body)


def build_dfam(srs: Srs) -> str:
    body = [document_header("Device family coverage", "DOC-DFAM")]
    for offset, (line, cells) in enumerate(parse_table_after(srs, 167), start=1):
        body.append(
            requirement(
                f"TC-DFAM-{offset:03d}",
                cells[0],
                f"Device-family coverage shall include {cells[0]}: {cells[1]}.",
                line,
                acceptance=cells[2],
                parents=["TC-DEV-001", "TC-FAM-DEV"],
                reference="R04,R05,R06,R07",
            )
        )
    return "".join(body)


def build_mx(srs: Srs) -> str:
    body = [document_header("Required verification matrix", "DOC-MX")]
    for offset, (line, cells) in enumerate(parse_table_after(srs, 468), start=1):
        body.append(
            requirement(
                f"TC-MX-{offset:03d}",
                cells[0],
                f"Verification coverage for {cells[0]} shall include: {cells[1]}",
                line,
                acceptance=cells[1],
                parents=["ATS-10", "TC-FAM-QA"],
            )
        )
    return "".join(body)


def build_met(srs: Srs) -> str:
    body = [document_header("Quantitative final acceptance factors", "DOC-MET")]
    for offset, (line, cells) in enumerate(parse_table_after(srs, 532), start=1):
        parents = ["TC-FAM-QA"]
        for gate in re.findall(r"G[0-5]", cells[1] + " " + cells[2]):
            parents.append(f"TC-GATE-{gate}")
        body.append(
            requirement(
                f"TC-MET-{offset:03d}",
                cells[0],
                f"The quantitative acceptance factor {cells[0]} shall meet threshold {cells[1]}.",
                line,
                acceptance=f"{cells[1]}; {cells[2]}",
                parents=parents,
            )
        )
    return "".join(body)


def build_qlf(srs: Srs) -> str:
    body = [document_header("Qualification provisions", "DOC-QLF")]
    n = 1

    def add(title: str, statement: str, line: int, parents: list[str], acceptance: str = "") -> None:
        nonlocal n
        body.append(
            requirement(
                f"TC-QLF-{n:03d}",
                title,
                statement,
                line,
                acceptance=acceptance or statement,
                parents=parents,
            )
        )
        n += 1

    add(
        "Independent encoding evidence",
        "A test which merely assembles and disassembles using two components generated from the same TableGen definition does not independently establish correct ISA encoding.",
        435,
        ["ATS-02", "TC-FAM-ISA", "TC-FAM-MC"],
    )
    add(
        "Oracle mismatch handling",
        "A GNU/QEMU mismatch is an anomaly, not automatic evidence that LLVM is wrong; the controlling specification and silicon evidence resolve the conflict.",
        435,
        ["ATS-10", "TC-FAM-QA"],
    )
    for line, cells in parse_table_after(srs, 439):
        add(
            cells[0],
            f"The verification team shall use {cells[0]} for {cells[1]}.",
            line,
            ["ATS-00", "TC-FAM-CM"],
            acceptance=cells[2],
        )
    add(
        "Instruction-form acceptance algorithm",
        srs.line(487),
        487,
        ["ATS-02", "TC-ISA-007", "TC-FAM-ISA"],
    )
    for step_line in range(489, 497):
        add(
            f"Instruction-form acceptance step {srs.line(step_line).split('.', 1)[0]}",
            srs.line(step_line),
            step_line,
            ["ATS-02", "TC-MC-003", "TC-FAM-MC"],
        )
    add(
        "Instruction-form denominator",
        srs.line(498),
        498,
        ["ATS-02", "TC-ISA-004", "TC-FAM-ISA"],
    )
    add(
        "Relocation acceptance algorithm",
        srs.line(502),
        502,
        ["ATS-03", "TC-ELF-003", "TC-FAM-ELF"],
    )
    add(
        "EABI acceptance fixtures",
        srs.line(506),
        506,
        ["ATS-05", "TC-FAM-ABI"],
    )
    for line in range(512, 516):
        add(
            f"Hardware evidence item {line - 511}",
            srs.line(line).lstrip("- ").strip(),
            line,
            ["ATS-11", "TC-HW-010", "TC-FAM-HW"],
        )
    add(
        "Hardware harness constraints",
        srs.line(517),
        517,
        ["ATS-11", "TC-FAM-HW"],
    )
    add(
        "Pairwise verification limits",
        srs.line(483),
        483,
        ["ATS-10", "TC-FAM-QA"],
    )
    return "".join(body)


def covered_by_tables(text: str, tc_rows: list[dict[str, str | int]]) -> bool:
    for row in tc_rows:
        if text in str(row["statement"]) or text in str(row["acceptance"]):
            return True
    return False


def build_nar(srs: Srs) -> str:
    body = [document_header("Narrative shall and must obligations", "DOC-NAR")]
    tc_rows = parse_tc_rows(srs)
    n = 1
    for line, sentence in sentence_obligations(srs):
        if covered_by_tables(sentence, tc_rows):
            continue
        if 435 <= line <= 517:
            continue
        if sentence.startswith("A frozen fixture generator"):
            continue
        parents = ["TC-FAM-CM"]
        if "triple" in sentence.lower() or "naming" in sentence.lower():
            parents = ["TC-FAM-SEL", "TC-SEL-001"]
        elif "hardware" in sentence.lower() or "board" in sentence.lower() or "flash" in sentence.lower():
            parents = ["TC-FAM-HW"]
        elif "trace" in sentence.lower() or "ledger" in sentence.lower():
            parents = ["TC-CM-009", "TC-FAM-CM"]
        elif "reference" in sentence.lower() or "document" in sentence.lower():
            parents = ["TC-SYS-004", "TC-FAM-SYS"]
        elif "device list" in sentence.lower() or "commercial-device" in sentence.lower():
            parents = ["TC-DEV-001", "TC-FAM-DEV"]
        body.append(
            requirement(
                f"TC-NAR-{n:03d}",
                short_title(sentence),
                sentence,
                line,
                parents=parents,
            )
        )
        n += 1
    return "".join(body)


def build_family(srs: Srs, family: str) -> str:
    body = [document_header(FAMILY_TITLES[family], f"DOC-TC-{family}")]
    for row in parse_tc_rows(srs):
        uid = str(row["uid"])
        if not uid.startswith(f"TC-{family}-"):
            continue
        statement = str(row["statement"])
        acceptance = str(row["acceptance"])
        reference = str(row["reference"])
        gate = str(row["gate"])
        parents = [f"TC-FAM-{family}", f"TC-GATE-{gate}"]
        parents.extend(FAMILY_ATS[family])
        parents.extend(expand_refs(reference))
        parents.extend(cited_tc_ids(statement + " " + acceptance, uid))
        if uid == "TC-SYS-008":
            parents.append("TC-FAM-CXX")
        shall_statement = statement[0].upper() + statement[1:]
        if not shall_statement.lower().startswith("the "):
            shall_statement = f"The toolchain shall {statement[0].lower() + statement[1:]}"
        else:
            shall_statement = f"{shall_statement.rstrip('.')}."
            if " shall " not in shall_statement.lower():
                shall_statement = f"The toolchain shall ensure that {statement[0].lower() + statement[1:]}"
        body.append(
            requirement(
                uid,
                statement,
                shall_statement if shall_statement.endswith(".") else shall_statement + ".",
                int(row["line"]),
                gate=gate,
                method=str(row["method"]),
                acceptance=acceptance,
                af_uid=f"AF-{uid}",
                reference=reference,
                parents=parents,
            )
        )
    return "".join(body)


def build_index() -> str:
    docs = SUPPORT_DOCS + TC_DOCS
    chunks = [
        "[DOCUMENT]\n",
        "TITLE: LLVM TriCore TC1.6.2 Software Requirements\n",
        "UID: DOC-SRS-LLVM-TRICORE-TC162\n",
        "VERSION: 0.1.0\n",
        "DATE: 2027-01-01\n",
        "OPTIONS:\n",
        "  MARKUP: Markdown\n",
        "  ROOT: True\n",
        "\n",
        "[GRAMMAR]\n",
        "IMPORT_FROM_FILE: grammar.sgra\n",
        "\n",
    ]
    for name in docs:
        chunks.append("[DOCUMENT_FROM_FILE]\n")
        chunks.append(f"FILE: {name}.sdoc\n")
        chunks.append("\n")
    return "".join(chunks)


BUILDERS = {
    "FAM": build_fam,
    "ATS": build_ats,
    "REF": build_ref,
    "DEC": build_dec,
    "GATE": build_gate,
    "NAME": build_name,
    "DFAM": build_dfam,
    "MX": build_mx,
    "MET": build_met,
    "QLF": build_qlf,
    "NAR": build_nar,
}


def write_doc(name: str) -> Path:
    srs = Srs(SRS_PATH)
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    if name == "INDEX":
        text = build_index()
        path = OUT_DIR / "index.sdoc"
    elif name in BUILDERS:
        text = BUILDERS[name](srs)
        path = OUT_DIR / f"{name}.sdoc"
    elif name.startswith("TC-") and name[3:] in FAMILIES:
        text = build_family(srs, name[3:])
        path = OUT_DIR / f"{name}.sdoc"
    else:
        raise SystemExit(f"unknown document {name}")
    path.write_text(text, encoding="utf-8")
    return path


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--doc", required=True, help="Document stem, INDEX, or TC-<FAMILY>")
    args = parser.parse_args()
    path = write_doc(args.doc)
    print(path)


if __name__ == "__main__":
    main()
