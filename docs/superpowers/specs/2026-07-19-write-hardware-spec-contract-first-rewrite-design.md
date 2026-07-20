# Contract-First Rewrite of `write-hardware-spec`

Date: 2026-07-19
Status: Approved design

## Context

`write-hardware-spec` is the primary contract between hardware architecture, RTL implementation, and verification in this repository. Its current progressive-disclosure refactor reduced `SKILL.md`, but it also allowed normative guidance to be duplicated or contradicted by templates and examples. The previous verification workspace identified unsafe FIFO timing advice, imprecise valid/ready wording, vacuous assertions, stale behavioral evidence, and undeclared workflow dependencies.

The rewrite will make the skill self-consistent and mechanically checkable without treating mechanical checks as proof of semantic correctness.

## Goals

- Make `SKILL.md` the sole normative contract for hardware specifications.
- Express requirements as explicit **REQUIRED**, **CONDITIONAL**, and **RECOMMENDED** rules.
- Define an unambiguous workflow from requirements discovery through reviewed specification and implementation handoff.
- Require complete, two-way traceability among requirements, FSM transitions, and tests.
- Correct ready/valid, FIFO status timing, reset, and assertion guidance.
- Keep templates and examples useful without allowing them to redefine the contract.
- Add a deterministic validator for structural and traceability failures.
- Remove the stale `write-hardware-spec-workspace` only after the rewritten skill passes validation.

## Scope

Product changes are limited to:

```text
plugins/digital-design-skills/skills/write-hardware-spec/
|-- SKILL.md
|-- agents/
|   `-- openai.yaml          # refresh only if the rewrite makes it stale
|-- references/
|   |-- templates.md
|   |-- example-spec.md
|   `-- review-checklist.md
`-- scripts/
    `-- validate_spec.py
```

It will also delete `write-hardware-spec-workspace/` after successful verification.

Plugin manifests and marketplace metadata are out of scope. `write-hardware-test-bench` is already present as a sibling skill and will not be changed by this work. Existing unrelated working-tree changes remain untouched.

## Authority and File Boundaries

### `SKILL.md`

`SKILL.md` is the sole normative authority. It contains:

- required skill dependencies;
- the end-to-end workflow and stop conditions;
- output format selection;
- architecture, microarchitecture, and test-plan contracts;
- protocol, timing, reset, assertion, traceability, and diagram rules;
- the definition of done;
- independent review and implementation-handoff gates.

Safety-critical rules remain in `SKILL.md` even when a reference illustrates them. The rewrite favors correctness and unambiguous wording over minimizing line count, while remaining below the skill-system's practical size limit.

### References

Each reference begins with a banner stating that it is non-normative and that `SKILL.md` wins on conflict.

- `templates.md` contains copyable document and table structures only.
- `example-spec.md` is a complete, compliant synchronous-FIFO example.
- `review-checklist.md` challenges the normative contract without adding requirements.

Normative rules are not duplicated as independent prose in the references. References may quote or label the governing `SKILL.md` section when context is needed.

## Required Dependencies

- **REQUIRED BACKGROUND:** `superpowers:brainstorming` must run before every new specification and every update that changes externally visible behavior or microarchitecture decisions.
- `write-hardware-rtl` is required only when handing an approved specification to RTL implementation.
- `write-hardware-test-bench` is required only when handing an approved specification to verification.

If a required dependency for the current workflow stage is unavailable, the skill stops and reports the missing prerequisite. It does not silently substitute an ad hoc process.

## Workflow

```text
Load contract and stage dependencies
                 |
                 v
Inspect requirements or existing specification
                 |
                 v
Run superpowers:brainstorming
                 |
                 v
Choose merged or architecture + microarchitecture format
                 |
                 v
Draft specification and test plan
                 |
                 v
Run definition-of-done and mechanical checks
                 |
                 v
Dispatch independent review subagent
                 |
                 v
Resolve blocking decisions with the user
                 |
                 v
User approves frozen specification
                 |
                 v
Dispatch parallel RTL and testbench handoffs
```

The workflow stops when requirements are missing, a required dependency is unavailable, traceability is incomplete, a blocking review concern is unresolved, or the user has not approved the final specification. Architecture-affecting revisions invalidate prior approval and require another independent review. Self-review does not replace independent review.

Externally visible behavior is never invented to make drafting convenient. Ambiguities remain explicit open questions until the user decides them.

## Output Format Selection

A merged specification is permitted only for a single block without a pipeline, multiple FSMs, or independently reviewable sub-blocks.

Separate architecture and microarchitecture documents are **REQUIRED** for any block with:

- one or more pipeline stages;
- multiple FSMs;
- multiple independently reviewable sub-blocks; or
- a microarchitecture whose internal decisions would obscure the externally observable contract.

File names remain:

```text
spec/<block>_spec.md   # merged
spec/<block>_arch.md   # architecture
spec/<block>_uarch.md  # microarchitecture
```

## Normative Specification Contract

### Architecture

Architecture documents define observable behavior only. They include:

- purpose and scope;
- legal parameters, defaults, derived values, and illegal combinations;
- every port and protocol;
- numbered functional requirements (`FR-xx`);
- numbered timing requirements (`TR-xx`);
- reset-visible behavior;
- explicit non-goals; and
- an ASCII block diagram subordinate to the tables and requirements.

Architecture documents do not prescribe internal registers, state encodings, or implementation-specific signal names.

### Microarchitecture

Microarchitecture documents define implementation decisions and include:

- block and sub-block decomposition;
- internal signals and storage;
- pipeline stages, inter-stage registers, stall behavior, bubbles, replay, and flush behavior where applicable;
- FSM state and transition tables, with a stable `FSM-<NAME>-<NN>` ID for every transition, such as `FSM-CTRL-01`;
- reset value or explicit no-reset justification for every register and storage array;
- critical combinational paths and mitigation;
- ASCII pipeline/FSM/datapath diagrams where applicable; and
- a mapping from architecture requirements to the mechanisms that implement them.

### Protocol Semantics

For every valid/ready channel:

- valid must not wait for ready;
- a transfer occurs only when valid and ready are both asserted at the stated sampling edge;
- once valid is asserted without a transfer, valid and payload remain stable while stalled;
- after a transfer, the producer may present a new payload on the next cycle even when valid remains asserted;
- backpressure behavior and any permitted combinational dependencies are explicit; and
- exceptions such as flush or cancellation are explicit requirements.

The contract rejects the ambiguous rule that payload must remain stable for every cycle in which valid is high.

### Timing

Every `TR-xx` defines measurable values and reference points, including as applicable:

- clock/sampling edge;
- latency start and end events in cycles;
- sustained throughput;
- allowed and forbidden combinational paths;
- stall and flush effects; and
- reset assertion/deassertion and recovery timing.

Registered ready/valid/status signals are derived from the next-state value required for the following cycle. The contract forbids accepting a one-cycle-stale full indication when doing so could permit overflow.

### Test Plan and Traceability

- Functional requirements use `FR-xx` IDs.
- Timing requirements use `TR-xx` IDs.
- Every FSM transition has a stable `FSM-<NAME>-<NN>` transition ID.
- Tests use `T-xx` IDs.
- Every requirement and transition maps to at least one test.
- Every test maps back to at least one requirement or transition.
- Corner cases cover reset during operation, back-to-back activity, boundary values, simultaneous events, stall, and flush when applicable.
- Coverage points map to meaningful states, transitions, and concurrent events.

### Assertions

Assertions must be temporal or independently falsifiable. The specification rejects:

- direct restatements of combinational assignments;
- conditions made impossible by the same construction being asserted; and
- properties already implied entirely by another assertion.

The FIFO example will use transition properties such as count and pointer updates after accepted transfers, stall stability, range invariants, and ordering-related interface properties. It will remove definitional `full_o == ...` and handshake-derived no-overflow/no-underflow assertions.

### Diagrams

All specification diagrams use ASCII. Tables, equations, and numbered requirements are authoritative. Each diagram is small enough to read, uses the real signal names, and is followed by explanatory bullets. Mermaid, Graphviz, and image references are prohibited.

## Definition of Done

A specification is not ready for review or handoff until all applicable checks pass:

- legal parameters and illegal combinations are explicit;
- all ports and protocol roles are complete;
- every externally visible behavior has a requirement ID;
- all timing is quantified;
- simultaneous and boundary behavior is resolved;
- microarchitecture implements every architecture requirement;
- every register/storage element has reset treatment;
- FSM tables and diagrams agree;
- two-way test traceability is complete;
- assertions are non-vacuous;
- diagrams are ASCII and consistent with authoritative text;
- mechanical validation passes; and
- no unresolved placeholders remain.

## Deterministic Validator

Add `scripts/validate_spec.py` with this interface:

```text
python3 scripts/validate_spec.py <spec-file-or-directory> [--format merged|split|auto]
```

Requirement and transition definitions are recognized only in their governing Functional Requirements, Timing Requirements, and FSM Transitions sections. Occurrences in test tables and mapping tables are references, so legitimate cross-document mappings are not reported as duplicate definitions.

The validator exits nonzero and reports actionable file/line diagnostics for:

- missing required sections for the selected format;
- duplicate `FR`, `TR`, transition, or test IDs;
- requirements or transitions without tests;
- tests without a mapped requirement or transition;
- unresolved `TODO`, `TBD`, or placeholder markers;
- Mermaid, Graphviz, or raster/vector image references;
- vague unquantified timing phrases; and
- complex blocks represented by an incomplete split-document set when detectable.

It reports what it checked and explicitly states that passing does not establish protocol, architectural, or microarchitectural correctness. Those remain independent-review responsibilities.

The script uses only the Python standard library. It accepts both a single Markdown file and a directory, produces deterministic diagnostics, and does not modify inputs.

## Reference Rewrites

### `templates.md`

Templates mirror the normative headings and ID formats. Unsafe stale-full advice is replaced by either a combinational current-state flag or a registered next-state-derived flag. Pipeline and FSM templates include all required behavioral columns and stable transition IDs. Test tables demonstrate two-way traceability.

### `example-spec.md`

The FIFO remains a merged-format example but is rewritten to satisfy the complete contract:

- precise valid/ready stall wording;
- `FR-xx` and `TR-xx` IDs;
- complete test mappings;
- safe status timing;
- every register/storage reset treatment;
- temporal, independently falsifiable assertions;
- consistent waveform tables; and
- a contents section for navigation.

### `review-checklist.md`

The checklist mirrors each definition-of-done category. It distinguishes mechanical failures from design-judgment concerns and retains ranked findings with alternatives. It introduces no requirements absent from `SKILL.md`.

## Error Handling

- Missing input specification for an update: stop and request the file or correct path.
- Missing behavioral decision: record an open question and stop that branch of drafting.
- Validator failure: correct the specification before independent review.
- Blocking review concern: present alternatives to the user; do not finalize or hand off.
- Architecture-affecting correction: invalidate approval and repeat independent review.
- Missing handoff skill: stop before implementation dispatch and identify the missing dependency.

## Verification

Before completion:

1. Run the canonical skill validator on the skill directory.
2. Check every relative Markdown link and fenced code block.
3. Run `validate_spec.py` against the rewritten FIFO example.
4. Exercise each validator failure category with temporary deliberately broken fixtures.
5. Confirm the validator never modifies its inputs.
6. Scan the four skill documents for duplicated or contradictory normative rules.
7. Confirm only the approved skill directory, design/plan documents, and requested workspace deletion changed.

Delete `write-hardware-spec-workspace/` only after steps 1-6 pass. The deletion is intentional and final for untracked workspace artifacts.

## Acceptance Criteria

- `SKILL.md` is the sole normative contract and declares Superpowers explicitly.
- All four Markdown files agree on ready/valid, status timing, reset, traceability, assertion, and diagram rules.
- The FIFO example passes the bundled validator and a semantic manual audit.
- Deliberately malformed fixtures fail for the expected reason.
- The skill passes canonical structural validation.
- No plugin-manifest, sibling skill, or unrelated user-owned file is modified.
- `write-hardware-spec-workspace/` is absent after successful verification.
