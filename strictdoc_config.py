# Purpose: Configure StrictDoc for the llvm-project-tricore requirements tree.
# Rationale: HTML export and the local server need a stable project title and input root.
# Assumptions: Requirement sources live under reqs/ and HTML is published separately to docs/reqs/.
# Constraints: Keep LLVM documentation workflows unchanged; this config only covers StrictDoc.
# Reference: plans/20270101_011646_strictdoc-linked-requirements.md
# Reference: plans/00_LLVM_TriCore_TC162_SRS.md:7
from strictdoc.core.project_config import ProjectConfig


def create_config() -> ProjectConfig:
    return ProjectConfig(
        project_title="llvm-project-tricore",
        project_features=[
            "TABLE_SCREEN",
            "TRACEABILITY_SCREEN",
            "DEEP_TRACEABILITY_SCREEN",
            "SEARCH",
            "TRACEABILITY_MATRIX_SCREEN",
            "REQUIREMENT_TO_SOURCE_TRACEABILITY",
        ],
        include_doc_paths=[
            "/reqs/",
        ],
        source_root_path=".",
        include_source_paths=[
            "/llvm/**",
            "/clang/**",
            "/lld/**",
            "/compiler-rt/**",
        ],
    )
