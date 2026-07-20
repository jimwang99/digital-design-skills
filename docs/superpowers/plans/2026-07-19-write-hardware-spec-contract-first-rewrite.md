# `write-hardware-spec` Contract-First Rewrite Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Rewrite `write-hardware-spec` as the authoritative, traceable hardware-specification contract, add a deterministic structural validator, correct every bundled reference, and remove the stale verification workspace after all checks pass.

**Architecture:** `SKILL.md` becomes the only normative source. Three explicitly non-normative references provide templates, a worked FIFO example, and an independent-review checklist. A standard-library Python CLI performs deterministic structural and traceability checks while clearly deferring semantic correctness to independent review.

**Tech Stack:** Markdown, Python 3 standard library, YAML skill metadata, Git, repository-local shell checks.

## Global Constraints

- Follow the approved design at `docs/superpowers/specs/2026-07-19-write-hardware-spec-contract-first-rewrite-design.md`.
- Product changes are limited to `plugins/digital-design-skills/skills/write-hardware-spec/` plus deletion of `write-hardware-spec-workspace/` after validation.
- Do not modify plugin manifests, sibling skills, `TODO.md`, root `LEARNINGS.md`, or unrelated dirty-tree files.
- Preserve and build on the user's current uncommitted edits in the target skill; never reset or overwrite unrelated changes.
- `SKILL.md` is the sole normative contract. References must be labeled non-normative and must not introduce independent requirements.
- `superpowers:brainstorming` is an explicit prerequisite for new specs and behavior-changing updates.
- `write-hardware-rtl` and sibling `write-hardware-test-bench` are handoff-stage dependencies.
- All diagrams in generated specs are ASCII; tables, equations, and numbered requirements are authoritative.
- Validator code uses only the Python 3 standard library and never modifies its inputs.
- Do not delete `write-hardware-spec-workspace/` until every required validation command passes.
- Stage files explicitly in every commit so pre-existing user changes outside the task are never included.

## File Map

- Modify: `plugins/digital-design-skills/skills/write-hardware-spec/SKILL.md` — sole normative workflow and hardware-specification contract.
- Modify: `plugins/digital-design-skills/skills/write-hardware-spec/agents/openai.yaml` — UI description aligned with the rewritten contract.
- Modify: `plugins/digital-design-skills/skills/write-hardware-spec/references/templates.md` — non-normative copyable structures.
- Modify: `plugins/digital-design-skills/skills/write-hardware-spec/references/example-spec.md` — compliant merged FIFO example.
- Modify: `plugins/digital-design-skills/skills/write-hardware-spec/references/review-checklist.md` — independent semantic-review checklist mirroring the contract.
- Create: `plugins/digital-design-skills/skills/write-hardware-spec/scripts/validate_spec.py` — deterministic, read-only validator.
- Delete after verification: `write-hardware-spec-workspace/` — stale, untracked evaluation artifacts.

---

### Task 1: Build the Deterministic Specification Validator

**Files:**
- Create: `plugins/digital-design-skills/skills/write-hardware-spec/scripts/validate_spec.py`

**Interfaces:**
- Consumes: one Markdown spec file or a directory containing Markdown specs; optional `--format auto|merged|split`.
- Produces: deterministic `path:line: CODE: message` diagnostics, a checked-file summary, a semantic-review disclaimer, and exit status `0` for success or `1` for validation failure.
- Python API: `validate(target: Path, requested_format: str) -> Report` and `main(argv: Sequence[str] | None = None) -> int`.

- [ ] **Step 1: Run a failing validator contract test**

Run this before creating the script:

```bash
python3 plugins/digital-design-skills/skills/write-hardware-spec/scripts/validate_spec.py --help
```

Expected: FAIL with Python reporting that `validate_spec.py` does not exist.

- [ ] **Step 2: Create the complete validator with `apply_patch`**

Implement these exact public structures:

```python
@dataclass(frozen=True, order=True)
class Diagnostic:
    path: str
    line: int
    code: str
    message: str


@dataclass(frozen=True)
class Report:
    files: tuple[str, ...]
    diagnostics: tuple[Diagnostic, ...]

    @property
    def ok(self) -> bool:
        return not self.diagnostics


def validate(target: Path, requested_format: str = "auto") -> Report:
    """Read target specs and return deterministic diagnostics without mutation."""


def main(argv: Sequence[str] | None = None) -> int:
    """Run the CLI; return 0 for a clean report and 1 for validation errors."""
```

Use these ID grammars:

```python
FR_RE = re.compile(r"\bFR-\d{2,}\b")
TR_RE = re.compile(r"\bTR-\d{2,}\b")
FSM_RE = re.compile(r"\bFSM-[A-Z][A-Z0-9]*(?:-[A-Z0-9]+)*-\d{2,}\b")
TEST_RE = re.compile(r"\bT-\d{2,}\b")
```

Implement the following behavior in one focused module:

1. Discover a single `.md` file or recursively discover sorted `.md` files under a directory. Emit `INPUT_NOT_FOUND` or `NO_MARKDOWN` diagnostics for invalid input.
2. Parse ATX headings with their one-based start lines and section ranges. Normalize headings by removing Markdown emphasis/backticks, collapsing whitespace, and lowercasing.
3. Infer `merged` from a lone `_spec.md`/ordinary Markdown file and `split` from `_arch.md`/`_uarch.md` names. An explicit `--format` overrides inference.
4. Require these exact normalized sections:

```python
MERGED_REQUIRED = (
    "purpose", "parameters", "interfaces", "functional requirements",
    "timing requirements", "non-goals", "block diagram",
    "implementation detail", "test plan",
)
ARCH_REQUIRED = (
    "purpose", "parameters", "interfaces", "functional requirements",
    "timing requirements", "non-goals", "block diagram",
)
UARCH_REQUIRED = (
    "block diagram", "sub-block decomposition", "reset behavior",
    "critical timing paths", "test plan",
)
```

5. In split mode, require a matched `<block>_arch.md` and `<block>_uarch.md` pair. Emit `SPLIT_PAIR_MISSING` for either missing half.
6. Treat IDs inside Functional Requirements, Timing Requirements, and headings containing `Transitions` as definitions. Treat IDs in the Test Plan as references. Emit deterministic diagnostics for duplicate definitions, duplicate test definitions, uncovered definitions, and tests without a same-row requirement/transition mapping.
7. In transition-table sections, require every non-header/non-separator table row to contain an `FSM-<NAME>-<NN>` ID; emit `FSM_ID_MISSING` otherwise.
8. Emit `UNRESOLVED_MARKER` for `\b(?:TODO|TBD|FIXME)\b`, `{{...}}`, or angle-bracket tokens beginning with `INSERT`, `PLACEHOLDER`, or `TBD`.
9. Emit `FORBIDDEN_DIAGRAM` for Mermaid fences, Graphviz/dot `digraph`, or Markdown image links ending in `.png`, `.svg`, `.jpg`, or `.jpeg`.
10. Within Timing Requirements, emit `VAGUE_TIMING` for `low latency`, `high throughput`, `fast`, or `quick` when the line has no numeric quantity after requirement IDs are removed.
11. In merged mode, emit `COMPLEX_REQUIRES_SPLIT` when a `Pipeline Stages` heading or a phrase matching `\b\d+-stage pipelin` is present.
12. Sort diagnostics by `(path, line, code, message)`. Print all diagnostics, then `Checked N Markdown file(s).` and `Mechanical validation does not establish semantic hardware correctness; independent review is still required.`
13. Use `argparse` with positional `target` and `--format` choices `auto`, `merged`, and `split`.

Use this complete implementation as the starting point; do not replace specified diagnostics with prose-only checks:

```python
#!/usr/bin/env python3
"""Mechanical validation for hardware specification Markdown files."""

from __future__ import annotations

import argparse
import re
from dataclasses import dataclass
from pathlib import Path
from typing import Callable, Sequence


HEADING_RE = re.compile(r"^(#{1,6})\s+(.+?)\s*$")
FR_RE = re.compile(r"\bFR-\d{2,}\b")
TR_RE = re.compile(r"\bTR-\d{2,}\b")
FSM_RE = re.compile(r"\bFSM-[A-Z][A-Z0-9]*(?:-[A-Z0-9]+)*-\d{2,}\b")
TEST_RE = re.compile(r"\bT-\d{2,}\b")
MARKER_RE = re.compile(
    r"\b(?:TODO|TBD|FIXME)\b|\{\{[^{}\n]+\}\}|<(?:INSERT|PLACEHOLDER|TBD)[^>\n]*>",
    re.IGNORECASE,
)
FORBIDDEN_DIAGRAM_RES = (
    re.compile(r"```\s*mermaid", re.IGNORECASE),
    re.compile(r"\bdigraph\b", re.IGNORECASE),
    re.compile(r"!\[[^]]*\]\([^)]*\.(?:png|svg|jpe?g)(?:[?#][^)]*)?\)", re.IGNORECASE),
)
VAGUE_TIMING_RE = re.compile(
    r"\b(?:low latency|high throughput|fast|quick)\b", re.IGNORECASE
)
COMPLEX_PIPELINE_RE = re.compile(r"\b\d+-stage\s+pipelin", re.IGNORECASE)

MERGED_REQUIRED = (
    "purpose",
    "parameters",
    "interfaces",
    "functional requirements",
    "timing requirements",
    "non-goals",
    "block diagram",
    "implementation detail",
    "test plan",
)
ARCH_REQUIRED = (
    "purpose",
    "parameters",
    "interfaces",
    "functional requirements",
    "timing requirements",
    "non-goals",
    "block diagram",
)
UARCH_REQUIRED = (
    "block diagram",
    "sub-block decomposition",
    "reset behavior",
    "critical timing paths",
    "test plan",
)


@dataclass(frozen=True, order=True)
class Diagnostic:
    path: str
    line: int
    code: str
    message: str


@dataclass(frozen=True)
class Report:
    files: tuple[str, ...]
    diagnostics: tuple[Diagnostic, ...]

    @property
    def ok(self) -> bool:
        return not self.diagnostics


@dataclass(frozen=True)
class Heading:
    level: int
    title: str
    normalized: str
    line: int
    end_line: int


@dataclass(frozen=True)
class Document:
    path: Path
    lines: tuple[str, ...]
    headings: tuple[Heading, ...]


def _normalize_heading(title: str) -> str:
    cleaned = re.sub(r"[`*_]", "", title)
    return re.sub(r"\s+", " ", cleaned).strip().lower()


def _read_document(path: Path) -> Document:
    lines = tuple(path.read_text().splitlines())
    raw: list[tuple[int, int, str]] = []
    for line_number, line in enumerate(lines, start=1):
        match = HEADING_RE.match(line)
        if match:
            raw.append((line_number, len(match.group(1)), match.group(2).strip()))

    headings: list[Heading] = []
    for index, (line_number, level, title) in enumerate(raw):
        end_line = len(lines)
        for next_line, next_level, _ in raw[index + 1 :]:
            if next_level <= level:
                end_line = next_line - 1
                break
        headings.append(
            Heading(level, title, _normalize_heading(title), line_number, end_line)
        )
    return Document(path, lines, tuple(headings))


def _section(document: Document, name: str) -> Heading | None:
    return next(
        (heading for heading in document.headings if heading.normalized == name), None
    )


def _section_lines(
    document: Document, predicate: Callable[[Heading], bool]
) -> list[tuple[int, str]]:
    selected: list[tuple[int, str]] = []
    for heading in document.headings:
        if not predicate(heading):
            continue
        for line_number in range(heading.line + 1, heading.end_line + 1):
            selected.append((line_number, document.lines[line_number - 1]))
    return selected


def _definition_pattern(id_pattern: str) -> re.Pattern[str]:
    return re.compile(
        rf"^\s*(?:(?:\d+[.)]|[-*])\s+)?(?:\|\s*)?(?:\*\*|`)?"
        rf"(?P<id>{id_pattern})(?:\*\*|`)?(?=\s*[:|]|\b)"
    )


FR_DEFINITION_RE = _definition_pattern(r"FR-\d{2,}")
TR_DEFINITION_RE = _definition_pattern(r"TR-\d{2,}")
FSM_DEFINITION_RE = _definition_pattern(
    r"FSM-[A-Z][A-Z0-9]*(?:-[A-Z0-9]+)*-\d{2,}"
)
TEST_DEFINITION_RE = _definition_pattern(r"T-\d{2,}")


def _discover(target: Path) -> tuple[list[Path], list[Diagnostic]]:
    if not target.exists():
        return [], [Diagnostic(str(target), 0, "INPUT_NOT_FOUND", "target does not exist")]
    if target.is_file():
        if target.suffix.lower() != ".md":
            return [], [
                Diagnostic(str(target), 0, "NO_MARKDOWN", "target is not a Markdown file")
            ]
        return [target], []
    paths = sorted(path for path in target.rglob("*.md") if path.is_file())
    if not paths:
        return [], [
            Diagnostic(str(target), 0, "NO_MARKDOWN", "directory contains no Markdown files")
        ]
    return paths, []


def _infer_format(paths: Sequence[Path]) -> str:
    if any(path.name.endswith(("_arch.md", "_uarch.md")) for path in paths):
        return "split"
    return "merged"


def _missing_sections(
    document: Document, required: Sequence[str]
) -> list[Diagnostic]:
    present = {heading.normalized for heading in document.headings}
    return [
        Diagnostic(
            str(document.path),
            1,
            "MISSING_SECTION",
            f"missing required section: {name}",
        )
        for name in required
        if name not in present
    ]


def _is_transition_row(line: str) -> bool:
    stripped = line.strip()
    if not stripped.startswith("|"):
        return False
    cells = [cell.strip() for cell in stripped.strip("|").split("|")]
    if len(cells) < 3:
        return False
    if all(re.fullmatch(r":?-{3,}:?", cell or "-") for cell in cells):
        return False
    return cells[0].lower() not in {"id", "transition id"}


def _add_definitions(
    destination: dict[str, list[tuple[str, int]]],
    document: Document,
    lines: Sequence[tuple[int, str]],
    pattern: re.Pattern[str],
) -> None:
    for line_number, line in lines:
        match = pattern.match(line)
        if match:
            destination.setdefault(match.group("id"), []).append(
                (str(document.path), line_number)
            )


def _validate_ids(documents: Sequence[Document]) -> list[Diagnostic]:
    definitions: dict[str, list[tuple[str, int]]] = {}
    tests: dict[str, list[tuple[str, int]]] = {}
    test_mappings: dict[str, set[str]] = {}
    diagnostics: list[Diagnostic] = []

    for document in documents:
        _add_definitions(
            definitions,
            document,
            _section_lines(document, lambda heading: heading.normalized == "functional requirements"),
            FR_DEFINITION_RE,
        )
        _add_definitions(
            definitions,
            document,
            _section_lines(document, lambda heading: heading.normalized == "timing requirements"),
            TR_DEFINITION_RE,
        )
        transition_lines = _section_lines(
            document, lambda heading: "transitions" in heading.normalized
        )
        _add_definitions(
            definitions, document, transition_lines, FSM_DEFINITION_RE
        )
        for line_number, line in transition_lines:
            if _is_transition_row(line) and not FSM_DEFINITION_RE.match(line):
                diagnostics.append(
                    Diagnostic(
                        str(document.path),
                        line_number,
                        "FSM_ID_MISSING",
                        "FSM transition row has no stable FSM-<NAME>-<NN> ID",
                    )
                )

        test_lines = _section_lines(
            document, lambda heading: heading.normalized == "test plan"
        )
        for line_number, line in test_lines:
            match = TEST_DEFINITION_RE.match(line)
            if not match:
                continue
            test_id = match.group("id")
            tests.setdefault(test_id, []).append((str(document.path), line_number))
            mapped = set(FR_RE.findall(line)) | set(TR_RE.findall(line)) | set(FSM_RE.findall(line))
            test_mappings.setdefault(test_id, set()).update(mapped)
            if not mapped:
                diagnostics.append(
                    Diagnostic(
                        str(document.path),
                        line_number,
                        "TEST_WITHOUT_MAPPING",
                        f"{test_id} does not map to an FR, TR, or FSM transition",
                    )
                )

    for identifier, locations in definitions.items():
        if len(locations) > 1:
            for path, line in locations[1:]:
                diagnostics.append(
                    Diagnostic(path, line, "DUPLICATE_DEFINITION", f"duplicate definition: {identifier}")
                )
    for identifier, locations in tests.items():
        if len(locations) > 1:
            for path, line in locations[1:]:
                diagnostics.append(
                    Diagnostic(path, line, "DUPLICATE_TEST", f"duplicate test definition: {identifier}")
                )

    covered = set().union(*test_mappings.values()) if test_mappings else set()
    for identifier, locations in definitions.items():
        if identifier not in covered:
            path, line = locations[0]
            diagnostics.append(
                Diagnostic(
                    path,
                    line,
                    "UNCOVERED_REQUIREMENT",
                    f"no test maps to {identifier}",
                )
            )
    return diagnostics


def _validate_hygiene(
    documents: Sequence[Document], selected_format: str
) -> list[Diagnostic]:
    diagnostics: list[Diagnostic] = []
    for document in documents:
        for line_number, line in enumerate(document.lines, start=1):
            if MARKER_RE.search(line):
                diagnostics.append(
                    Diagnostic(
                        str(document.path), line_number, "UNRESOLVED_MARKER", "unresolved marker"
                    )
                )
            if any(pattern.search(line) for pattern in FORBIDDEN_DIAGRAM_RES):
                diagnostics.append(
                    Diagnostic(
                        str(document.path), line_number, "FORBIDDEN_DIAGRAM", "diagram is not ASCII"
                    )
                )

        timing_lines = _section_lines(
            document, lambda heading: heading.normalized == "timing requirements"
        )
        for line_number, line in timing_lines:
            without_ids = FR_RE.sub("", TR_RE.sub("", FSM_RE.sub("", TEST_RE.sub("", line))))
            if VAGUE_TIMING_RE.search(without_ids) and not re.search(r"\d", without_ids):
                diagnostics.append(
                    Diagnostic(
                        str(document.path),
                        line_number,
                        "VAGUE_TIMING",
                        "timing phrase has no numeric quantity",
                    )
                )

        if selected_format == "merged":
            has_pipeline_heading = any(
                heading.normalized == "pipeline stages" for heading in document.headings
            )
            has_pipeline_phrase = any(
                COMPLEX_PIPELINE_RE.search(line) for line in document.lines
            )
            if has_pipeline_heading or has_pipeline_phrase:
                diagnostics.append(
                    Diagnostic(
                        str(document.path),
                        1,
                        "COMPLEX_REQUIRES_SPLIT",
                        "pipelined block requires architecture and microarchitecture documents",
                    )
                )
    return diagnostics


def validate(target: Path, requested_format: str = "auto") -> Report:
    """Read target specs and return deterministic diagnostics without mutation."""
    paths, diagnostics = _discover(target)
    if not paths:
        return Report((), tuple(sorted(diagnostics)))

    documents = [_read_document(path) for path in paths]
    selected_format = _infer_format(paths) if requested_format == "auto" else requested_format

    if selected_format == "merged":
        for document in documents:
            diagnostics.extend(_missing_sections(document, MERGED_REQUIRED))
    else:
        arch = {path.name[: -len("_arch.md")]: path for path in paths if path.name.endswith("_arch.md")}
        uarch = {path.name[: -len("_uarch.md")]: path for path in paths if path.name.endswith("_uarch.md")}
        if not arch and not uarch:
            diagnostics.append(
                Diagnostic(
                    str(target),
                    0,
                    "SPLIT_PAIR_MISSING",
                    "split format requires <block>_arch.md and <block>_uarch.md",
                )
            )
        for block in sorted(set(arch) | set(uarch)):
            if block not in arch:
                diagnostics.append(
                    Diagnostic(str(target), 0, "SPLIT_PAIR_MISSING", f"missing {block}_arch.md")
                )
            if block not in uarch:
                diagnostics.append(
                    Diagnostic(str(target), 0, "SPLIT_PAIR_MISSING", f"missing {block}_uarch.md")
                )
        for document in documents:
            if document.path.name.endswith("_arch.md"):
                diagnostics.extend(_missing_sections(document, ARCH_REQUIRED))
            elif document.path.name.endswith("_uarch.md"):
                diagnostics.extend(_missing_sections(document, UARCH_REQUIRED))

    diagnostics.extend(_validate_ids(documents))
    diagnostics.extend(_validate_hygiene(documents, selected_format))
    return Report(
        tuple(str(path) for path in paths),
        tuple(sorted(set(diagnostics))),
    )


def main(argv: Sequence[str] | None = None) -> int:
    """Run the CLI; return 0 for a clean report and 1 for validation errors."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("target", type=Path)
    parser.add_argument(
        "--format",
        choices=("auto", "merged", "split"),
        default="auto",
        dest="requested_format",
    )
    args = parser.parse_args(argv)
    report = validate(args.target, args.requested_format)
    for diagnostic in report.diagnostics:
        location = diagnostic.path
        if diagnostic.line:
            location += f":{diagnostic.line}"
        print(f"{location}: {diagnostic.code}: {diagnostic.message}")
    print(f"Checked {len(report.files)} Markdown file(s).")
    print(
        "Mechanical validation does not establish semantic hardware correctness; "
        "independent review is still required."
    )
    return 0 if report.ok else 1


if __name__ == "__main__":
    raise SystemExit(main())
```

- [ ] **Step 3: Run the complete validator behavior test**

Run:

````bash
python3 - <<'PY'
import hashlib
import subprocess
import tempfile
from pathlib import Path

validator = Path("plugins/digital-design-skills/skills/write-hardware-spec/scripts/validate_spec.py")

valid = """# Demo Spec
## Purpose
Demo.
## Parameters
None.
## Interfaces
None.
## Functional Requirements
| ID | Requirement |
|---|---|
| FR-01 | Produce a result. |
## Timing Requirements
| ID | Requirement | Value |
|---|---|---|
| TR-01 | Latency | 1 cycle |
## Non-Goals
- No buffering.
## Block Diagram
```
+------+\n| demo |\n+------+
```
## Implementation Detail
No state.
## Test Plan
| ID | Maps To | Check |
|---|---|---|
| T-01 | FR-01, TR-01 | Result appears after 1 cycle. |
"""

invalid = valid.replace("## Non-Goals\n- No buffering.\n", "")
invalid = invalid.replace("| TR-01 | Latency | 1 cycle |", "| TR-01 | Latency | low latency |")
invalid += "\nTODO\n```mermaid\ngraph TD\n```\n## Pipeline Stages\nlow latency\n"

with tempfile.TemporaryDirectory() as raw:
    root = Path(raw)
    good = root / "demo_spec.md"
    bad = root / "bad_spec.md"
    good.write_text(valid)
    bad.write_text(invalid)
    before = hashlib.sha256(good.read_bytes()).hexdigest()

    ok = subprocess.run(
        ["python3", str(validator), str(good), "--format", "merged"],
        text=True, capture_output=True,
    )
    assert ok.returncode == 0, ok.stdout + ok.stderr
    assert "independent review is still required" in ok.stdout

    failed = subprocess.run(
        ["python3", str(validator), str(bad), "--format", "merged"],
        text=True, capture_output=True,
    )
    assert failed.returncode == 1
    for code in (
        "MISSING_SECTION", "UNRESOLVED_MARKER", "FORBIDDEN_DIAGRAM",
        "VAGUE_TIMING", "COMPLEX_REQUIRES_SPLIT",
    ):
        assert code in failed.stdout, (code, failed.stdout)

    after = hashlib.sha256(good.read_bytes()).hexdigest()
    assert before == after, "validator modified its input"

print("validator contract tests passed")
PY
````

Expected: `validator contract tests passed`.

- [ ] **Step 4: Test traceability and FSM failures**

Run:

````bash
python3 - <<'PY'
import subprocess
import tempfile
from pathlib import Path

validator = Path("plugins/digital-design-skills/skills/write-hardware-spec/scripts/validate_spec.py")
broken = """# Broken Spec
## Purpose
Demo.
## Parameters
None.
## Interfaces
None.
## Functional Requirements
| ID | Requirement |
|---|---|
| FR-01 | First definition. |
| FR-01 | Duplicate definition. |
## Timing Requirements
| ID | Requirement | Value |
|---|---|---|
| TR-01 | Latency | 1 cycle |
| TR-02 | Throughput | 1 item/cycle |
## Non-Goals
- None.
## Block Diagram
```
+------+\n| demo |\n+------+
```
## Implementation Detail
### FSM Transitions
| ID | From | To | Condition |
|---|---|---|---|
| FSM-CTRL-01 | Idle | Run | start |
| | Run | Idle | done |
## Test Plan
| ID | Maps To | Check |
|---|---|---|
| T-01 | FR-01 | Functional behavior. |
| T-02 | | Missing mapping. |
"""

with tempfile.TemporaryDirectory() as raw:
    path = Path(raw) / "broken_spec.md"
    path.write_text(broken)
    result = subprocess.run(
        ["python3", str(validator), str(path), "--format", "merged"],
        text=True, capture_output=True,
    )
    assert result.returncode == 1, result.stdout + result.stderr
    for code in (
        "DUPLICATE_DEFINITION", "UNCOVERED_REQUIREMENT",
        "TEST_WITHOUT_MAPPING", "FSM_ID_MISSING",
    ):
        assert code in result.stdout, (code, result.stdout)

print("traceability and FSM failure tests passed")
PY
````

Expected: `traceability and FSM failure tests passed`.

- [ ] **Step 5: Commit the validator**

```bash
git add plugins/digital-design-skills/skills/write-hardware-spec/scripts/validate_spec.py
git commit -m "feat: add hardware spec contract validator"
```

---

### Task 2: Rewrite the Normative Skill Contract

**Files:**
- Modify: `plugins/digital-design-skills/skills/write-hardware-spec/SKILL.md`
- Modify: `plugins/digital-design-skills/skills/write-hardware-spec/agents/openai.yaml`

**Interfaces:**
- Consumes: user requirements or an existing hardware specification and the prerequisite `superpowers:brainstorming` workflow.
- Produces: a mechanically valid, independently reviewed, user-approved merged spec or architecture/uarchitecture pair ready for parallel RTL/testbench handoff.

- [ ] **Step 1: Run a failing normative-contract check**

```bash
python3 - <<'PY'
from pathlib import Path

text = Path("plugins/digital-design-skills/skills/write-hardware-spec/SKILL.md").read_text()
required = (
    "**REQUIRED BACKGROUND:** `superpowers:brainstorming`",
    "## Normative Contract",
    "### Protocol Semantics",
    "`TR-xx`",
    "`FSM-<NAME>-<NN>`",
    "## Definition of Done",
    "scripts/validate_spec.py",
    "User Approval Gate",
)
missing = [item for item in required if item not in text]
assert not missing, f"missing contract elements: {missing}"
PY
```

Expected: FAIL listing missing contract elements.

- [ ] **Step 2: Replace `SKILL.md` with the contract-first structure**

Use `apply_patch`. Preserve valid frontmatter but make the description trigger for creating, updating, reviewing, and finalizing architecture/microarchitecture specifications before RTL or testbench work.

Use this exact section order:

```markdown
# Write Hardware Spec
## Purpose
## Required Skills
## Workflow
## Stop Conditions
## Output Format Selection
## Normative Contract
### Architecture Contract
### Microarchitecture Contract
### Protocol Semantics
### Timing and Reset
### Test Plan and Traceability
### Assertions and Coverage
### Diagrams
## Definition of Done
## Independent Review Gate
## User Approval Gate
## Implementation Handoff
## References
```

The content must implement every normative rule in the approved design, including:

- explicit **REQUIRED**, **CONDITIONAL**, and **RECOMMENDED** labels;
- mandatory `superpowers:brainstorming` before new specs and behavior-changing updates;
- no invented externally visible behavior;
- objective merged-versus-split criteria;
- `FR-xx`, `TR-xx`, `FSM-<NAME>-<NN>`, and `T-xx` grammars;
- two-way traceability;
- precise valid/ready stall semantics;
- numeric timing endpoints and legal/forbidden combinational paths;
- next-state derivation for registered status/ready/valid signals;
- reset treatment for every register and storage array;
- non-vacuous temporal assertions;
- ASCII-only diagrams subordinate to tables/equations;
- mechanical validation followed by mandatory independent review;
- user approval before freezing and handing off a spec;
- re-review after architecture-affecting changes; and
- parallel handoff to sibling `write-hardware-rtl` and `write-hardware-test-bench` skills.

State that references are non-normative and `SKILL.md` wins on conflict. Remove the old duplicated examples and the conditional instruction to skip brainstorming for standard blocks.

- [ ] **Step 3: Refresh UI metadata**

Set `agents/openai.yaml` to:

```yaml
interface:
  display_name: "Write Hardware Spec"
  short_description: "Define reviewed, traceable RTL specifications"
  default_prompt: "Use $write-hardware-spec to develop and review a traceable hardware architecture and microarchitecture specification before RTL or testbench implementation."
```

- [ ] **Step 4: Re-run the normative-contract check and canonical skill validation**

Re-run Step 1; expected: PASS with no output.

Then run:

```bash
uv run --with pyyaml python /Users/bytedance/env/agents/skills/.system/skill-creator/scripts/quick_validate.py plugins/digital-design-skills/skills/write-hardware-spec
```

Expected: `Skill is valid!`

- [ ] **Step 5: Commit the normative contract**

```bash
git add plugins/digital-design-skills/skills/write-hardware-spec/SKILL.md \
  plugins/digital-design-skills/skills/write-hardware-spec/agents/openai.yaml
git commit -m "refactor: make hardware spec skill contract authoritative"
```

---

### Task 3: Rewrite the Non-Normative Templates

**Files:**
- Modify: `plugins/digital-design-skills/skills/write-hardware-spec/references/templates.md`

**Interfaces:**
- Consumes: the normative headings and ID grammar from `SKILL.md`.
- Produces: copyable merged, architecture, microarchitecture, requirements, FSM, test, timing, reset, and ASCII diagram templates that introduce no new rules.

- [ ] **Step 1: Run the failing template audit**

```bash
python3 - <<'PY'
from pathlib import Path

text = Path("plugins/digital-design-skills/skills/write-hardware-spec/references/templates.md").read_text()
assert "NON-NORMATIVE" in text
assert "accept one-cycle stale" not in text
for token in ("TR-01", "FSM-CTRL-01", "Maps To", "next-state"):
    assert token in text, token
PY
```

Expected: FAIL because the current template lacks the banner/IDs and contains unsafe stale-full guidance.

- [ ] **Step 2: Rewrite `templates.md` with `apply_patch`**

Start with this banner:

```markdown
> **NON-NORMATIVE REFERENCE:** `SKILL.md` is the sole contract. These structures are illustrative; if any example conflicts with `SKILL.md`, follow `SKILL.md`.
```

Retain a contents section. Provide complete copyable templates for:

- merged, architecture, and microarchitecture outlines;
- parameter and interface tables;
- protocol statements with stall-only stability;
- functional (`FR-xx`) and timing (`TR-xx`) requirement tables;
- sub-block and pipeline tables including stall, bubble/replay, flush, and inter-stage registers;
- FSM states and transitions with an ID column containing `FSM-CTRL-01`;
- reset treatment and critical path tables;
- functional/timing/FSM/corner test tables with `T-xx` and `Maps To` columns;
- assertion and coverage lists; and
- small ASCII block, waveform, pipeline, and FSM diagrams.

Replace the unsafe full-detection mitigation with two safe alternatives:

```markdown
| Full detection | `count_q` -> `full_o` | Keep `full_o` combinational from current registered occupancy, or register `full_o` from `count_d` for the next cycle; never register stale `count_q` status. |
```

- [ ] **Step 3: Re-run the template audit**

Expected: PASS with no output.

- [ ] **Step 4: Commit the templates**

```bash
git add plugins/digital-design-skills/skills/write-hardware-spec/references/templates.md
git commit -m "docs: align hardware spec templates with contract"
```

---

### Task 4: Rewrite the Independent Review Checklist

**Files:**
- Modify: `plugins/digital-design-skills/skills/write-hardware-spec/references/review-checklist.md`

**Interfaces:**
- Consumes: a mechanically clean draft spec and every definition-of-done category from `SKILL.md`.
- Produces: ranked semantic findings; each finding includes issue, impact, 2-3 alternatives with trade-offs, and an explicit user decision when required.

- [ ] **Step 1: Run the failing checklist-alignment test**

```bash
python3 - <<'PY'
from pathlib import Path

text = Path("plugins/digital-design-skills/skills/write-hardware-spec/references/review-checklist.md").read_text()
for token in (
    "NON-NORMATIVE", "Mechanical Preconditions", "FR-xx", "TR-xx",
    "FSM-<NAME>-<NN>", "two-way traceability", "User Approval",
):
    assert token in text, token
PY
```

Expected: FAIL listing missing alignment tokens.

- [ ] **Step 2: Rewrite the checklist with `apply_patch`**

Use these sections:

```markdown
# Hardware Specification Independent Review Checklist
## Mechanical Preconditions
## Architecture Review
## Microarchitecture Review
## Protocol Review
## Timing and Reset Review
## Traceability, Assertions, and Coverage Review
## Diagram Review
## Finding Format
## Review Exit Criteria
```

Begin with the non-normative banner. Require the reviewer to stop and return mechanical failures rather than spending semantic-review effort on an invalid draft. Mirror every definition-of-done category without adding new requirements. Preserve blocking/important/suggestion rankings and require 2-3 alternatives with pros/cons for each concern. State that only the user approves externally visible behavior and that blocking concerns prevent handoff.

- [ ] **Step 3: Re-run the checklist-alignment test**

Expected: PASS with no output.

- [ ] **Step 4: Commit the checklist**

```bash
git add plugins/digital-design-skills/skills/write-hardware-spec/references/review-checklist.md
git commit -m "docs: align hardware spec independent review gate"
```

---

### Task 5: Rewrite and Validate the Worked FIFO Example

**Files:**
- Modify: `plugins/digital-design-skills/skills/write-hardware-spec/references/example-spec.md`

**Interfaces:**
- Consumes: the merged-format contract and templates.
- Produces: a validator-clean synchronous FIFO spec demonstrating correct ready/valid behavior, timing, reset, two-way traceability, and non-vacuous assertions.

- [ ] **Step 1: Run the validator against the current example to establish failure**

```bash
python3 plugins/digital-design-skills/skills/write-hardware-spec/scripts/validate_spec.py \
  plugins/digital-design-skills/skills/write-hardware-spec/references/example-spec.md \
  --format merged
```

Expected: FAIL because the current example has no `TR-xx` definitions/mappings and does not follow the rewritten contract.

- [ ] **Step 2: Rewrite `example-spec.md` with `apply_patch`**

Keep the synchronous FIFO behavior already chosen by the example: power-of-two `Depth >= 2`, no cut-through, a write stalls for one cycle when full even if a read succeeds simultaneously, combinational memory read, and count-derived ready/valid/status.

Add the non-normative banner and contents section. Use the exact merged heading contract. Preserve `FR-01` through `FR-08`, but make protocol stability apply only while stalled. Define at least these timing requirements:

```markdown
| ID | Requirement | Value |
|---|---|---|
| TR-01 | Write-to-read latency | 1 cycle from accepted write to readable output when previously empty |
| TR-02 | Sustained throughput | 1 accepted write and 1 accepted read per cycle when neither boundary blocks its channel |
| TR-03 | Write-data combinational path | No `wr_data_i` to `rd_data_o` path |
| TR-04 | Read-data path | Combinational `mem[rd_ptr_q]` to `rd_data_o` path is allowed |
| TR-05 | Handshake status paths | No input-to-`wr_ready_o` or input-to-`rd_valid_o` combinational path |
| TR-06 | Reset recovery | Accept a write 1 cycle after reset deassertion |
```

Map every `FR-xx` and `TR-xx` to at least one `T-xx` in the same test row, and map every corner test to a requirement. Keep unique test IDs.

Replace definitional/vacuous assertions with temporal or independently falsifiable properties such as:

```markdown
- `ASSERT_COUNT_RANGE`: `count_q <= Depth`
- `ASSERT_COUNT_INC`: `wr_en && !rd_en |=> count_q == $past(count_q) + 1`
- `ASSERT_COUNT_DEC`: `!wr_en && rd_en |=> count_q == $past(count_q) - 1`
- `ASSERT_COUNT_HOLD`: `wr_en == rd_en |=> count_q == $past(count_q)`
- `ASSERT_WR_PTR_ADVANCE`: `wr_en |=> wr_ptr_q == ptr_inc($past(wr_ptr_q))`
- `ASSERT_RD_PTR_ADVANCE`: `rd_en |=> rd_ptr_q == ptr_inc($past(rd_ptr_q))`
- `ASSERT_READ_STALL_STABLE`: `rd_valid_o && !rd_ready_i |=> rd_valid_o && $stable(rd_data_o)`
```

Do not include direct `full_o == ...`, `empty_o == ...`, handshake-derived no-overflow, or handshake-derived no-underflow assertions. Explain memory's explicit no-reset justification. Keep waveform tables cycle-consistent and ASCII-only.

- [ ] **Step 3: Run mechanical validation**

Re-run Step 1.

Expected:

```text
Checked 1 Markdown file(s).
Mechanical validation does not establish semantic hardware correctness; independent review is still required.
```

Exit status must be `0`.

- [ ] **Step 4: Run targeted semantic consistency checks**

```bash
python3 - <<'PY'
from pathlib import Path

text = Path("plugins/digital-design-skills/skills/write-hardware-spec/references/example-spec.md").read_text()
assert "NON-NORMATIVE" in text
assert "stable while `rd_valid_o` is asserted" not in text
assert "accept one-cycle stale" not in text
for forbidden in (
    "ASSERT_NO_OVERFLOW", "ASSERT_NO_UNDERFLOW",
    "ASSERT_FULL_CONSISTENT", "ASSERT_EMPTY_CONSISTENT",
):
    assert forbidden not in text, forbidden
for required in ("TR-01", "TR-06", "ASSERT_COUNT_INC", "ASSERT_READ_STALL_STABLE"):
    assert required in text, required
PY
```

Expected: PASS with no output.

- [ ] **Step 5: Commit the worked example**

```bash
git add plugins/digital-design-skills/skills/write-hardware-spec/references/example-spec.md
git commit -m "docs: correct hardware spec worked example"
```

---

### Task 6: Integrate, Verify, and Remove the Stale Workspace

**Files:**
- Verify: `plugins/digital-design-skills/skills/write-hardware-spec/**`
- Delete: `write-hardware-spec-workspace/`

**Interfaces:**
- Consumes: all rewritten skill artifacts.
- Produces: a structurally valid skill with internally consistent references and no stale verification workspace.

- [ ] **Step 1: Run canonical skill validation**

```bash
uv run --with pyyaml python /Users/bytedance/env/agents/skills/.system/skill-creator/scripts/quick_validate.py \
  plugins/digital-design-skills/skills/write-hardware-spec
```

Expected: `Skill is valid!`

- [ ] **Step 2: Validate Markdown links and code fences**

```bash
python3 - <<'PY'
import re
from pathlib import Path

root = Path("plugins/digital-design-skills/skills/write-hardware-spec")
errors = []
for path in sorted(root.rglob("*.md")):
    text = path.read_text()
    if text.count("```") % 2:
        errors.append(f"{path}: unbalanced code fences")
    for target in re.findall(r"(?<!!)\[[^]]*\]\(([^)#]+)(?:#[^)]+)?\)", text):
        if "://" not in target and not (path.parent / target).resolve().exists():
            errors.append(f"{path}: missing link target {target}")
assert not errors, "\n".join(errors)
print("Markdown integrity checks passed")
PY
```

Expected: `Markdown integrity checks passed`.

- [ ] **Step 3: Re-run all validator contract tests and the FIFO example**

Re-run Task 1 Steps 3-4 and Task 5 Steps 3-4.

Expected: every positive fixture exits `0`; every deliberately broken fixture exits `1` with the expected diagnostic codes; input hashes remain unchanged.

- [ ] **Step 4: Audit authority and contradictions**

Run:

```bash
rg -n "accept one-cycle stale|stable while .*valid.* asserted|ASSERT_NO_OVERFLOW|ASSERT_NO_UNDERFLOW|```mermaid|\bdigraph\b" \
  plugins/digital-design-skills/skills/write-hardware-spec
```

Expected: no matches except explicit statements that prohibit a phrase, if any. Inspect such prohibition matches manually and confirm no reference recommends them.

Also confirm every reference starts with `NON-NORMATIVE`, `SKILL.md` contains the complete definition of done, and `review-checklist.md` introduces no requirement absent from `SKILL.md`.

- [ ] **Step 5: Check whitespace and the dirty-tree boundary**

```bash
git diff --check
git status --short
```

Expected: `git diff --check` prints nothing. `git status --short` may still show pre-existing user changes, but no task-created change may exist outside the approved skill directory, this plan/design documentation, or the requested workspace deletion.

- [ ] **Step 6: Remove the exact stale workspace only after Steps 1-5 pass**

Resolve and inspect the target first:

```bash
test "$(pwd)" = "/Users/bytedance/projs/digital-design-skills"
test -d "/Users/bytedance/projs/digital-design-skills/write-hardware-spec-workspace"
find "/Users/bytedance/projs/digital-design-skills/write-hardware-spec-workspace" -maxdepth 2 -print | sed -n '1,120p'
```

Then delete only the authorized directory:

```bash
rm -rf -- "/Users/bytedance/projs/digital-design-skills/write-hardware-spec-workspace"
test ! -e "/Users/bytedance/projs/digital-design-skills/write-hardware-spec-workspace"
```

Expected: the final `test` exits `0`. This removes untracked evaluation artifacts permanently; Git cannot recover them.

- [ ] **Step 7: Run final validation after cleanup**

Repeat Steps 1-5 and confirm the example still passes the bundled validator. Report the removed directory and its non-recoverability in the handoff.

- [ ] **Step 8: Commit any final approved skill-only corrections**

If final validation required a correction, stage only the specific target-skill files and commit:

```bash
git add plugins/digital-design-skills/skills/write-hardware-spec
git commit -m "fix: finalize hardware spec skill validation"
```

If no correction was needed, do not create an empty commit.
