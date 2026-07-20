---
name: write-hardware-spec
description: Use when writing or updating architecture or microarchitecture specifications for RTL blocks, before any RTL or testbench implementation
---

# Write Hardware Spec

## Overview

Define **what** the hardware block does (architecture) and **how** it does it (microarchitecture) before writing any RTL. The spec is the single source of truth that drives both `write-hardware-rtl` (implementation) and `write-hardware-test-bench` (verification).

**Core principle:** Every signal, timing constraint, and functional requirement appears in the spec before it appears in RTL or a testbench.

## When to Use

- Starting a new RTL block — write the spec first
- Refactoring or extending an existing block — update the spec first
- Unclear requirements — use spec writing to force clarity

**When NOT to use:**
- Testbench work with an existing spec → `write-hardware-test-bench`
- RTL coding with a finalized spec → `write-hardware-rtl`

## Spec Levels

```
New block?
 |-- no (refactor/extend) --> update the existing spec (same rules below)
 `-- yes --> Complex? (multi-stage pipeline, FSMs, multiple sub-blocks)
              |-- yes --> architecture spec, then microarch spec (two docs)
              `-- no  --> merged spec (one doc, simple block)

All paths --> derive test plan --> review --> hand off
```

**Simple blocks** (single-stage combinational, thin wrappers, simple registers): one merged document with microarchitecture-level detail.

**Complex blocks** (pipelined, multi-FSM, multiple sub-blocks): architecture spec first, then microarchitecture as a separate refinement.

## Architecture Spec

Defines the block from the **outside** — what it does, not how.

### 1. Purpose

One paragraph: what the block does, why it exists, what problem it solves.

### 2. Parameters

```markdown
| Parameter | Type | Default | Description |
|-----------|------|---------|-------------|
| DataWidth | int | 32 | Width of the data bus in bits |
| Depth | int | 16 | Number of entries (power of 2, >= 2) |
| AddrWidth | int | $clog2(Depth) | Derived — address width |
```

State constraints (power of 2, minimum value) in the table — the test plan may not demand configurations the spec never defines.

### 3. Interfaces

Every port, grouped by function. lowRISC naming (`_i`, `_o`, `_io`, `_ni`, `_no`).

```markdown
### Clock and Reset
| Port | Direction | Width | Description |
|------|-----------|-------|-------------|
| clk_i | input | 1 | Clock |
| rst_ni | input | 1 | Active-low async reset |

### Write Channel
| Port | Direction | Width | Description |
|------|-----------|-------|-------------|
| wr_valid_i | input | 1 | Write request valid |
| wr_ready_o | output | 1 | Write accepted |
| wr_data_i | input | DataWidth | Write data |
```

**Protocol for each channel:** State the handshake explicitly (valid/ready, valid-only, ready-only). Specify who may assert first, whether valid may depend on ready, and backpressure rules.

### 4. Functional Requirements

Numbered, each testable:

```markdown
1. **FR-01**: On a write handshake (wr_valid_i && wr_ready_o), data is stored.
2. **FR-02**: On a read handshake (rd_valid_o && rd_ready_i), the oldest entry is returned.
3. **FR-03**: When full, wr_ready_o deasserts — and stays low even if a read occurs the same cycle. The write may complete the following cycle.
4. **FR-04**: When empty, rd_valid_o deasserts.
```

Requirements must not contradict each other or the implementation detail. If a corner case (e.g., simultaneous events at a boundary) has two defensible behaviors, pick one and state it.

### 5. Timing Requirements

Quantified — no "low latency":

```markdown
| Requirement | Value | Notes |
|-------------|-------|-------|
| Write-to-read latency | 1 cycle | Data readable one cycle after write |
| Throughput | 1 entry/cycle | Sustained, both channels |
| Combinational paths | No comb path wr_data_i → rd_data_o | Write data must be registered |
| Reset recovery | 1 cycle | Functional one cycle after rst_ni deasserts |
```

### 6. Non-Goals

What the block does NOT do — prevents scope creep:

```markdown
- No ECC or parity protection
- No multi-clock-domain support
- No out-of-order read
```

## Microarchitecture Spec

Defines **how** the block implements the architecture.

### 1. Block Diagram

Required, even for simple blocks. See [Diagrams](#diagrams).

### 2. Sub-Block Decomposition

For each internal sub-block or pipeline stage — function, signals, behavior:

```markdown
### Write Pointer
- **Function**: Next write address, wraps at Depth
- **Signals**: wr_ptr_q (registered), wr_ptr_d (combinational next)
- **Behavior**: Increments on write handshake, wraps via truncation (power-of-2)

### Status Logic
- **Function**: Derives full/empty from entry count
- **full**: count_q == Depth
- **empty**: count_q == 0
```

Note: pointer-comparison full/empty schemes (extra wrap bit, or last-op flag) also work, but a last-op flag is ambiguous under simultaneous read+write — prefer a count or wrap-bit scheme.

### 3. Pipeline Stages (if applicable)

```markdown
| Stage | Name | Function | Inputs | Outputs | Stall Condition |
|-------|------|----------|--------|---------|-----------------|
| 0 | Fetch | Read I-cache | PC | raw_instr | i-cache miss |
| 1 | Align | Extract instr from line | raw_instr | instr, valid | None |
```

For each stage specify: behavior on stall (hold, bubble, replay), behavior on flush, inter-stage register names. Include a pipeline diagram (see [Diagrams](#diagrams)).

### 4. FSM Definitions (if applicable)

Transition table is authoritative; add an ASCII state sketch.

```markdown
### States
| State | Encoding | Description |
|-------|----------|-------------|
| StIdle | 2'b00 | No active request |
| StCh0 | 2'b01 | Servicing channel 0 |
| StCh1 | 2'b10 | Servicing channel 1 |

### Transitions
| From | To | Condition |
|------|----|-----------|
| StIdle | StCh0 | ch0_req_i && (!ch1_req_i \|\| last_grant_q == 1) |
| StIdle | StCh1 | ch1_req_i && (!ch0_req_i \|\| last_grant_q == 0) |
| StCh0 | StIdle | ch0_done |
| StCh1 | StIdle | ch1_done |
```

### 5. Critical Timing Paths

```markdown
| Path | From → To | Mitigation |
|------|-----------|------------|
| Full detection | wr_ptr_d → wr_ready_o | Register full flag, accept one-cycle stale |
| Read data | memory → rd_data_o | Output register stage |
```

### 6. Reset Behavior

Every register's reset value, and what is NOT reset (with justification):

```markdown
| Signal | Reset Value | Notes |
|--------|-------------|-------|
| wr_ptr_q | '0 | Known state required |
| mem[] | — | Not reset — gated by valid pointers |
```

## Test Plan

Derived directly from the spec.

### Rules

1. **Every FR-xx → at least one T-xx test** — check the mapping is complete before finishing
2. **Every FSM transition → one test**
3. **Every timing requirement → one test**
4. **Corner cases**: reset during operation, back-to-back, boundary values, simultaneous events
5. **Assertion list**: feeds RTL `ASSERT` statements per `write-hardware-rtl`. Each assertion must be falsifiable — if its condition is already impossible by construction or by another assertion, delete it.
6. **Coverage targets**: functional cover points mapping to `cover property` in RTL

### Structure

```markdown
### Functional Tests
| ID | Requirement | Description | Stimulus | Expected |
|----|-------------|-------------|----------|----------|
| T-01 | FR-01 | Single write | wr_valid=1, wr_data=0xAB | wr_ready=1, data stored |
| T-05 | FR-03 | R+W when full | Both valid+ready asserted | Read succeeds, write stalls, completes next cycle |

### Timing Tests
| ID | Requirement | Description | Check |
|----|-------------|-------------|-------|
| T-10 | Write-to-read latency | Write then read next cycle | Data available 1 cycle later |

### FSM Tests (per FSM)
| ID | Transition | Stimulus | Expected |
|----|------------|----------|----------|
| T-20 | StIdle → StCh0 | ch0_req=1, ch1_req=0 | grant_ch0=1 |

### Corner Cases
| ID | Description | Stimulus | Expected |
|----|-------------|----------|----------|
| T-30 | Reset during operation | Assert rst_ni mid-transfer | Clean recovery |

### Assertion Coverage
- ASSERT_KNOWN on all outputs
- ASSERT: wr_ready_o must not assert when full
- ASSERT: no memory write when full without simultaneous read
```

## Merged Format (Simple Blocks)

One document, all sections:

```markdown
# <Block Name> Spec

## Purpose
## Parameters
## Interfaces
## Functional Requirements
## Timing Requirements
## Non-Goals
## Block Diagram          (required — see Diagrams)
## Interface Timing       (recommended for non-trivial handshakes)
## Implementation Detail  (signal names, FSM states, reset values, critical paths)
## Test Plan
```

Skip the separate architecture document and deep sub-block decomposition — but keep one block diagram.

## Diagrams

**ASCII art is REQUIRED for every diagram** — in specs and in flowcharts alike. No Mermaid, no graphviz, no image files. ASCII renders everywhere, diffs cleanly, and survives tooling changes. Follow every diagram with a bullet list explaining the elements. **Tables are authoritative; diagrams aid understanding.**

If a diagram gets too complicated to draw clearly in ASCII, do one or more of:
- **Split it** into several smaller diagrams
- **Draw separate diagrams at different abstraction levels** (top-level boxes first, then per-sub-block detail)
- **Replace drawing with descriptive comments** — bullets, signal equations, tables

Never produce one dense drawing.

### Conventions

- Boxes for storage/sub-blocks, `-->` for signal flow, signal names from the spec (`wr_ptr_q`, not "Write Pointer Logic")
- Interface timing: cycle-by-cycle **waveform table**, not a drawing

| Spec level | Diagram | Form |
|------------|---------|------|
| Architecture | Block diagram | ASCII boxes + arrows |
| Architecture | Interface timing | Waveform table |
| Microarch | Pipeline | ASCII stages left-to-right |
| Microarch | FSM | Transition table + ASCII state sketch |
| Microarch | Datapath | Signal equations, small ASCII if helpful |

### Block diagram

```
              +-----------------------------------------+
 wr_valid_i ->|                                         |<- rd_ready_i
 wr_ready_o <-|  wr_ptr_q --> mem[Depth] <-- rd_ptr_q   |-> rd_valid_o
 wr_data_i -->|                  |                      |-> rd_data_o
              |               count_q                   |-> full_o, empty_o
              +-----------------------------------------+
                              sync_fifo
```

- `mem[Depth]`: storage; written at `wr_ptr_q` on write handshake, read at `rd_ptr_q`
- `count_q`: occupancy; drives `full_o`/`empty_o` and the ready/valid outputs

### Waveform table (interface timing)

```
cycle        :  0    1    2    3
wr_valid_i   :  0    1    1    0
wr_data_i    :  -    A    B    -
rd_valid_o   :  0    0    1    1
rd_data_o    :  -    -    A    B
```

- One column per cycle; values sampled at the rising edge
- A valid/ready handshake completes when both are 1 in the **same** column — ready is not a "response" arriving later

### Pipeline

```
 +----------------+  if_id_reg  +----------------+  id_ex_reg  +----------------+
 | S0: Fetch      | ==========> | S1: Decode     | ==========> | S2: Execute    |
 | PC, I-Mem read |             | decoder, RF rd |             | ALU, writeback |
 +----------------+             +----------------+             +----------------+
         ^                              ^
         +-------- stall / flush -------+
```

### FSM sketch

```
        +---------------- ch0_done ----------------+
        v                                          |
     StIdle -------- ch0 wins arbitration ------> StCh0
        |  ^
        |  +------------- ch1_done -------------+
        +------- ch1 wins arbitration ------> StCh1
```

- Win conditions are in the transition table — the sketch shows shape, not detail

Full worked example: [references/example-spec.md](references/example-spec.md).

## Spec File Naming

```
spec/
  <block_name>_arch.md        # Architecture spec (complex blocks)
  <block_name>_uarch.md       # Microarchitecture spec (complex blocks)
  <block_name>_spec.md        # Merged spec (simple blocks)
```

Place in `spec/` at the project root or alongside the RTL source.

## Spec Review

The spec **must be reviewed before implementation**, in a separate subagent.

**Brainstorm first** (invoke `superpowers:brainstorming`) when the design has non-obvious tradeoffs: FIFO vs credit-based flow control, multiple valid pipeline partitions, novel requirements, performance/area/power tradeoffs. Skip for well-understood blocks (standard FIFO, register bank, known arbiter).

### Review Subagent

Dispatch via the Agent tool. Its job is to challenge the spec, not rubber-stamp it. The prompt must instruct it to:

1. **Read the full spec**
2. **Challenge each section**:
   - Purpose: scope clear? hidden assumptions?
   - Interfaces: missing signals? handshake fully specified? simpler interface possible?
   - Functional requirements: ambiguous? contradictory? missing edge cases?
   - Timing: achievable? comb-path constraints realistic?
   - Non-goals: implicit non-goals that should be explicit?
   - Microarchitecture: right decomposition? consistent with the requirements?
   - FSMs: unreachable states? missing transitions?
   - Test plan: every requirement tested? corner cases covered? assertions falsifiable?
   - Diagrams: consistent with the tables?
3. **For each concern**: the issue, why it matters, 2-3 alternatives with pros/cons
4. **Output**: issues ranked (blocking / important / suggestion), recommended changes, questions for the user

### Review Flow

```
Spec drafted
     |
     v
Dispatch review subagent  <--------------------+
     |                                         |
     v                                         |
Present issues + alternatives to user          |
     |                                         |
     v                                         |
Update spec with user decisions                |
     |                                         |
     v                                         |
Architecture changed? -- yes (re-review) ------+
     |
     no
     |
     v
Spec finalized
```

**The user makes all design decisions.** The subagent surfaces issues — it does not change the spec.

## Handoff to Implementation

After the spec is finalized, use the Agent tool to launch **two parallel subagents** in a single message. Both read the spec; the testbench is written against the **spec**, not the RTL, so there is no dependency between them.

1. **RTL subagent** — prompt includes: spec file path, target output path (`rtl/<block>.sv`), and the explicit instruction **"Use the Skill tool to invoke `write-hardware-rtl` before writing any code"**
2. **Testbench subagent** — prompt includes: spec file path, the test plan section, target output path (`tb/tb_<block>.cpp`), and the explicit instruction **"Use the Skill tool to invoke `write-hardware-test-bench` before writing any code"**

| Consumer | Spec sections used |
|----------|--------------------|
| `write-hardware-rtl` | Interfaces, Parameters, FSMs, Reset behavior, Assertions, Timing, Diagrams |
| `write-hardware-test-bench` | Test plan, Functional/Timing requirements, Corner cases, Coverage points, Interface timing |

After both complete, integration (lint, build, run) follows the workflows in `write-hardware-rtl` and `write-hardware-test-bench` — not this skill.

## Common Mistakes

| Mistake | Fix |
|---------|-----|
| Skipping non-goals | Always state what the block does NOT do |
| Vague timing ("low latency") | Quantify: "1-cycle latency", "1 per cycle throughput" |
| Missing handshake protocol | State who asserts first, backpressure rules |
| Contradictory requirements (e.g., "both succeed when full" vs "ready = ~full") | Pick one behavior for boundary corner cases; check FRs against the implementation detail |
| Test plan without traceability | Every test references an FR-xx, timing req, or FSM transition — and every FR has a test |
| Vacuous assertions | If the condition is impossible by construction, the assertion checks nothing — delete it |
| No reset behavior section | RTL authors will guess wrong — specify every register |
| Comb path constraints missing | RTL authors won't know where pipeline registers go |
| Writing RTL before spec review | Spec review is cheaper than RTL rewrite |
| Over-specifying implementation in arch spec | Architecture says WHAT, not HOW |
| Diagram contradicts the tables | Tables are authoritative — fix the diagram, and check arrow directions match real signal flow |
| Claiming an output is "registered" when it's a mux of registers | A mux selecting from registered storage is still a comb path. Add a dedicated output register if truly registered output is required. |
| Registered ready/valid derived from current-state count | Use next-state (`_d`) count for the registered output's D input — `_q` is one cycle stale and permits an extra transfer with nowhere to store it. |
