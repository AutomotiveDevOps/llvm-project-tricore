# StrictDoc Linked Requirements from the TC1.6.2 SRS

## Decisions already made

- Source: [plans/00_LLVM_TriCore_TC162_SRS.md](plans/00_LLVM_TriCore_TC162_SRS.md) (SRS-LLVM-TRICORE-TC162, revision 0.1.0, status Proposed).
- StrictDoc under [reqs/sss/](reqs/sss/) becomes the source of truth. The markdown SRS remains the originating reference.
- Node STATUS is `Proposed`.
- Nodes include every numbered SRS ID plus newly numbered naming, family, gate, metric, qualification, and narrative `shall`/`must` obligations. `should` and `may` stay narrative.
- `AF-TC-*` stays a field on the parent `TC-*` node. `R01`–`R20` are first-class nodes.
- Parent links: each `TC-*` links to its family node, its ATS suite node(s), cited `TC-*` IDs, cited `R*` nodes, and its gate node.
- Family nodes are REQUIREMENT UIDs `TC-FAM-SYS` … `TC-FAM-CM`.
- New unnumbered obligations get stable prefixes: `TC-NAME-*`, `TC-DFAM-*`, `TC-GATE-*`, `TC-MET-*`, `TC-QLF-*`, `TC-NAR-*`, `TC-MX-*`.
- HTML is generated to [docs/reqs/](docs/reqs/), [docs/index.html](docs/index.html) links to that tree, and a GitHub Pages workflow publishes [docs/](docs/).
- `strictdoc-mcp` is currently unavailable; use the local StrictDoc 0.33.1 CLI. Retry MCP at execution start.
- Every commit cites the execution plan path and the originating SRS line, including requirement-generation commits.

## Document set

Root index: [reqs/sss/index.sdoc](reqs/sss/index.sdoc) includes the other documents.

- One file per `TC-*` family: `TC-SYS.sdoc`, `TC-SEL.sdoc`, `TC-DEV.sdoc`, `TC-ISA.sdoc`, `TC-MC.sdoc`, `TC-IR.sdoc`, `TC-ABI.sdoc`, `TC-CG.sdoc`, `TC-EXT.sdoc`, `TC-OPT.sdoc`, `TC-ELF.sdoc`, `TC-LD.sdoc`, `TC-RT.sdoc`, `TC-CXX.sdoc`, `TC-DBG.sdoc`, `TC-QA.sdoc`, `TC-HW.sdoc`, `TC-CM.sdoc`
- Supporting documents: `FAM.sdoc` (18 family nodes), `ATS.sdoc` (ATS-00..ATS-12), `REF.sdoc` (R01..R20), `DEC.sdoc` (DEC-001..DEC-010), `GATE.sdoc` (TC-GATE-G0..G5), `NAME.sdoc` (naming-table rows), `DFAM.sdoc` (device-family coverage rows), `MX.sdoc` (section 4.3 verification matrix), `MET.sdoc` (section 4.8 quantitative metrics), `QLF.sdoc` (section 4 algorithms, evidence classes, hardware evidence rules), `NAR.sdoc` (remaining `shall`/`must` sentences)

Custom grammar on each document, with fields: `UID`, `STATUS`, `TITLE`, `STATEMENT`, `RATIONALE`, `COMMENT`, `GATE`, `METHOD`, `ACCEPTANCE_FACTOR`, `AF_UID`, `REFERENCE`, `SOURCE`.

`SOURCE` records `plans/00_LLVM_TriCore_TC162_SRS.md:<line>`.

Example `TC-MC-003` (SRS line 212):

```
[REQUIREMENT]
UID: TC-MC-003
STATUS: Proposed
TITLE: Encode 16-bit and 32-bit forms exactly as defined by the ISA.
STATEMENT: The toolchain shall encode 16-bit and 32-bit forms exactly as defined by the ISA.
GATE: G1
METHOD: T
AF_UID: AF-TC-MC-003
ACCEPTANCE_FACTOR: For each enabled form, independent expected-byte test and round-trip test pass; no self-generated-only oracle.
REFERENCE: R02
SOURCE: plans/00_LLVM_TriCore_TC162_SRS.md:212
RELATIONS:
- TYPE: Parent
  VALUE: TC-FAM-MC
- TYPE: Parent
  VALUE: ATS-02
- TYPE: Parent
  VALUE: TC-GATE-G1
- TYPE: Parent
  VALUE: R02
```

## Trace model

```mermaid
flowchart TD
    TC[TC requirement] --> FAM[TC-FAM family]
    TC --> ATS[ATS suite]
    TC --> GATE[TC-GATE]
    TC --> REF[R reference]
    TC --> CITED[cited TC IDs]
    NAME[TC-NAME] --> SEL[TC-SEL requirements]
    DFAM[TC-DFAM] --> DEV[TC-DEV requirements]
    DEC[DEC decision] --> GATE
    ATS --> FAM
    MET[TC-MET] --> GATE
    QLF[TC-QLF] --> ATS
```

ATS-to-family mapping comes from SRS section 4.2 and 5.2. `TC-SYS-008` Parent-links to `TC-FAM-CXX`. Naming rows Parent-link to the matching `TC-SEL-*` nodes. Device-family rows Parent-link to `TC-DEV-001`.

## Generation, config, and Pages

- Add a one-shot converter [reqs/generate_from_srs.py](reqs/generate_from_srs.py) that parses the markdown tables and `shall`/`must` sentences, writes the `.sdoc` files, and does not invent ISA encodings, relocation IDs, or device lists. After generation, edit StrictDoc sources directly.
- Add [strictdoc_config.py](strictdoc_config.py) with project title `llvm-project-tricore`, input `reqs/`, and source root at the repository root.
- StrictDoc writes `<output-dir>/html`. Export with `--output-dir docs/reqs`, then publish the HTML tree at `docs/reqs/` so [docs/index.html](docs/index.html) can link to `reqs/index.html`.
- Add [.github/workflows/pages-reqs.yml](.github/workflows/pages-reqs.yml) to publish `docs/` on `main`. Leave existing LLVM documentation workflows unchanged.
- The directory-structure rule prefers `reqs/html/`. This plan follows the requested Pages location `docs/reqs/` instead.

## Commit and reference rules

Before any implementation file is written, save this plan as `plans/<YYYYMMDD_HHMMSS>_strictdoc-linked-requirements.md` and commit only that file.

Then commit every later edit on its own, push after each commit, and leave unrelated staged files (`.cursor/rules`, submodules, `AGENTS.md`) out of these commits.

Each commit message uses the project commit template. Because `reqs/` will exist, include `Requirements:` with the IDs that commit specifies, or `Requirements: N/A` for config, generator, HTML, and Pages files.

Each commit also records:

- `Reference: plans/<timestamp>_strictdoc-linked-requirements.md`
- `Reference: plans/00_LLVM_TriCore_TC162_SRS.md:<line>`

Python files get the matching `# Reference:` comment block.

The generated HTML tree is one StrictDoc export product. Commit that tree together after export so Pages has a complete site.

## Verification

- `strictdoc export reqs --formats=html --output-dir docs/reqs` succeeds with no dangling Parent UIDs.
- Spot-check `TC-MC-003`, `TC-SYS-008`, `ATS-02`, `R02`, `DEC-002`, `TC-GATE-G1`, one `TC-NAME-*`, and one `TC-NAR-*`.
- Confirm 200 `TC-*` UIDs, 18 family UIDs, 13 ATS UIDs, 20 reference UIDs, and 10 decision UIDs.
- Open `docs/index.html` and `docs/reqs/index.html` and confirm the index link.

## Out of scope

- Implementing the TriCore backend
- Filling G0 acquisition blockers (`R02`, exact ELF flags, device inventory)
- Qualifying the toolchain
- Changing LLVM source comments to cite requirements

## TODOs

- [x] Save the approved plan to plans/<YYYYMMDD_HHMMSS>_strictdoc-linked-requirements.md and commit only that file
- [x] Commit plans/00_LLVM_TriCore_TC162_SRS.md so SOURCE line references resolve in git
- [x] Add strictdoc_config.py and the shared StrictDoc grammar used by all sss documents
- [x] Add reqs/generate_from_srs.py to convert numbered IDs, tables, and shall/must sentences without inventing missing source facts
- [x] Generate FAM, ATS, REF, DEC, GATE, NAME, DFAM, MX, MET, QLF, and NAR documents with SOURCE lines and Parent links
- [x] Generate the 18 TC-* family documents with AF fields and Parent links to family, ATS, gate, references, and cited TC IDs
- [x] Add reqs/sss/index.sdoc that includes every generated document
- [x] Export HTML to docs/reqs/, add docs/index.html linking to that tree, and add the GitHub Pages workflow
- [x] Run StrictDoc export, check UID counts and Parent links, and confirm the Pages index link
