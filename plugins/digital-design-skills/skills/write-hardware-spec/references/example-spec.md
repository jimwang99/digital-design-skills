# Synchronous FIFO Spec (Merged Format)

Example of a **merged spec** for a simple block — a synchronous FIFO with valid/ready handshake.

---

## Purpose

A first-in-first-out buffer that decouples a producer from a consumer on the same clock domain. It absorbs bursts when the consumer stalls and provides backpressure to the producer when full.

## Parameters

| Parameter | Type | Default | Description |
|-----------|------|---------|-------------|
| DataWidth | int | 32 | Width of data bus in bits |
| Depth | int | 4 | Number of entries (power of 2, minimum 2) |
| AddrWidth | int | $clog2(Depth) | Derived — pointer width |

## Interfaces

### Clock and Reset

| Port | Direction | Width | Description |
|------|-----------|-------|-------------|
| clk_i | input | 1 | Clock |
| rst_ni | input | 1 | Active-low asynchronous reset |

### Write Channel (Producer → FIFO)

| Port | Direction | Width | Description |
|------|-----------|-------|-------------|
| wr_valid_i | input | 1 | Producer has data to write |
| wr_ready_o | output | 1 | FIFO can accept data |
| wr_data_i | input | DataWidth | Write data |

**Protocol:** Valid/ready handshake. Producer may assert `wr_valid_i` independent of `wr_ready_o`. Transfer occurs when both are high on the same rising clock edge. Producer must hold `wr_valid_i` and `wr_data_i` stable until the handshake completes. When full, `wr_ready_o` is low and stays low even if a read occurs the same cycle (see FR-05).

### Read Channel (FIFO → Consumer)

| Port | Direction | Width | Description |
|------|-----------|-------|-------------|
| rd_valid_o | output | 1 | FIFO has data available |
| rd_ready_i | input | 1 | Consumer can accept data |
| rd_data_o | output | DataWidth | Read data (oldest entry) |

**Protocol:** Valid/ready handshake. FIFO asserts `rd_valid_o` when non-empty. Transfer occurs when both `rd_valid_o` and `rd_ready_i` are high. FIFO must hold `rd_data_o` stable while `rd_valid_o` is asserted.

### Status

| Port | Direction | Width | Description |
|------|-----------|-------|-------------|
| full_o | output | 1 | FIFO is full |
| empty_o | output | 1 | FIFO is empty |
| count_o | output | AddrWidth+1 | Number of entries currently stored |

## Functional Requirements

1. **FR-01**: A write handshake stores `wr_data_i` into the next available slot.
2. **FR-02**: A read handshake returns the oldest stored entry on `rd_data_o`.
3. **FR-03**: `wr_ready_o` deasserts when full (`count_o == Depth`).
4. **FR-04**: `rd_valid_o` deasserts when empty (`count_o == 0`).
5. **FR-05**: Simultaneous read and write attempt when full: the read succeeds; the write stalls because `wr_ready_o` stays low. The write may complete the following cycle, after the count has decremented.
6. **FR-06**: Simultaneous write and read attempt when empty: the write succeeds; no read handshake occurs because `rd_valid_o` is low. The written data becomes readable the next cycle (no cut-through).
7. **FR-07**: `count_o` always reflects the exact number of stored entries.
8. **FR-08**: Ordering is strictly first-in-first-out — no reordering under any condition.

## Timing Requirements

| Requirement | Value | Notes |
|-------------|-------|-------|
| Write-to-read latency | 1 cycle | Newly written data readable next cycle (no cut-through) |
| Throughput | 1 entry/cycle | Sustained on both channels independently |
| Combinational paths | No comb path wr_data_i → rd_data_o | Write data is registered into mem first |
| Combinational paths | rd_data_o is a comb read mux of mem[rd_ptr_q] | Not a registered output — comb path rd_ptr_q/mem → rd_data_o |
| Combinational paths | No comb input → wr_ready_o / rd_valid_o | Both derive only from registered count_q |
| Reset recovery | 1 cycle | Empty and ready to accept one cycle after rst_ni rises |

## Non-Goals

- No asynchronous (cross-clock-domain) support
- No ECC or parity on stored data
- No fall-through / cut-through mode (if desired, change FR-06 and the latency requirement explicitly)
- No programmable almost-full / almost-empty thresholds

## Block Diagram

```
              +-----------------------------------------+
 wr_valid_i ->|                                         |<- rd_ready_i
 wr_ready_o <-|  wr_ptr_q --> mem[Depth] <-- rd_ptr_q   |-> rd_valid_o
 wr_data_i -->|                  |                      |-> rd_data_o
              |               count_q                   |-> full_o, empty_o, count_o
              +-----------------------------------------+
                              sync_fifo
```

- `mem[Depth]`: storage array; written at address `wr_ptr_q` on a write handshake, read combinationally at address `rd_ptr_q` onto `rd_data_o`
- `wr_ptr_q` / `rd_ptr_q`: write/read addresses; each increments on its channel's handshake
- `count_q`: occupancy counter; sole source of `full_o`, `empty_o`, `wr_ready_o`, `rd_valid_o`

## Interface Timing

Write two entries, then drain, with one simultaneous read+write. Values sampled at each rising edge:

```
cycle        :  0    1    2    3    4
wr_valid_i   :  0    1    1    0    0
wr_data_i    :  -    A    B    -    -
wr_ready_o   :  1    1    1    1    1
rd_ready_i   :  0    0    1    1    0
rd_valid_o   :  0    0    1    1    0
rd_data_o    :  -    -    A    B    -
count_q      :  0    0    1    1    0
```

- Cycle 1: write handshake stores A; `count_q` becomes 1 and `rd_valid_o` rises in cycle 2 — the 1-cycle write-to-read latency
- Cycle 2: write B and read A in the same cycle; `count_q` stays 1
- Cycle 3: read B; empty again from cycle 4
- A handshake completes when valid and ready are both 1 in the **same** column — ready is not a later "response"

Full-FIFO behavior (Depth = 2, full at cycle 0), showing FR-05:

```
cycle        :  0    1    2    3
count_q      :  2    2    1    2
wr_valid_i   :  1    1    1    0
wr_ready_o   :  0    0    1    0
rd_ready_i   :  0    1    0    0
rd_valid_o   :  1    1    1    1
```

- Cycle 1: read handshake while full; write stalls (`wr_ready_o` low despite the simultaneous read)
- Cycle 2: no longer full, `wr_ready_o` high, stalled write completes; full again in cycle 3

## Implementation Detail

### Internal Signals

| Signal | Width | Type | Description |
|--------|-------|------|-------------|
| mem[Depth] | DataWidth | reg array | Storage — not reset |
| wr_ptr_q | AddrWidth | ff | Write pointer (next write address) |
| rd_ptr_q | AddrWidth | ff | Read pointer (next read address) |
| count_q | AddrWidth+1 | ff | Number of stored entries |

### Write Path

```
wr_en = wr_valid_i & wr_ready_o          // write handshake
on wr_en: mem[wr_ptr_q] <= wr_data_i
wr_ptr_d = wr_en ? wr_ptr_q + 1 : wr_ptr_q   // wraps via truncation (power-of-2)
```

### Read Path

```
rd_en = rd_valid_o & rd_ready_i          // read handshake
rd_data_o = mem[rd_ptr_q]                // combinational read mux
rd_ptr_d = rd_en ? rd_ptr_q + 1 : rd_ptr_q
```

`rd_data_o` changes only when `rd_ptr_q` advances (on a handshake) or the addressed slot is written — the latter cannot happen while the slot holds valid unread data, so the hold-stable protocol requirement is met.

### Count and Status

```
count_d    = count_q + (wr_en ? 1 : 0) - (rd_en ? 1 : 0)
full_o     = (count_q == Depth)
empty_o    = (count_q == 0)
wr_ready_o = ~full_o
rd_valid_o = ~empty_o
```

`wr_ready_o = ~full_o` is what makes FR-05 hold: when full, the write stalls even during a simultaneous read, and there is no combinational path from `rd_ready_i` to `wr_ready_o`.

### Reset Behavior

| Signal | Reset Value | Notes |
|--------|-------------|-------|
| wr_ptr_q | '0 | Start at address 0 |
| rd_ptr_q | '0 | Start at address 0 |
| count_q | '0 | Empty after reset |
| mem[] | — | Not reset — gated by count/pointers |

### Critical Paths

| Path | Concern | Mitigation |
|------|---------|------------|
| count_q → full_o → wr_ready_o | Comparator + invert, short | Acceptable for typical depths |
| mem → rd_data_o | Depth-wide read mux | Acceptable for small Depth; add output register for deep FIFOs (changes latency to 2 cycles) |

For very deep FIFOs (Depth > 256), consider registering `full_o`/`empty_o` using next-state (`count_d`) detection — deriving a registered ready from stale `count_q` permits an extra transfer with nowhere to store it.

## Test Plan

### Functional Tests

| ID | Req | Description | Stimulus | Expected |
|----|-----|-------------|----------|----------|
| T-01 | FR-01 | Single write | wr_valid=1, wr_data=0xAA | wr_ready=1, count increments to 1 |
| T-02 | FR-02 | Single read after write | rd_ready=1 | rd_valid=1, rd_data=0xAA, count=0 |
| T-03 | FR-03 | Fill to capacity | Write Depth entries | wr_ready deasserts, full_o=1 |
| T-04 | FR-04 | Read until empty | Read all entries | rd_valid deasserts, empty_o=1 |
| T-05 | FR-05 | R+W attempt when full | Both valid+ready asserted while full | Read succeeds, write stalls (wr_ready=0), write completes next cycle, no overflow |
| T-06 | FR-06 | W+R attempt when empty | wr_valid=1 and rd_ready=1 while empty | Write succeeds, rd_valid stays 0 that cycle, data readable next cycle |
| T-07 | FR-07 | Count accuracy | Interleaved reads/writes | count_o matches occupancy every cycle |
| T-08 | FR-08 | FIFO ordering | Write 0x1, 0x2, 0x3, 0x4 | Read in same order |

### Timing Tests

| ID | Req | Description | Check |
|----|-----|-------------|-------|
| T-10 | Latency | Write then read next cycle | rd_data valid 1 cycle after write |
| T-11 | Throughput | Stream writes at full rate | No backpressure while count < Depth |
| T-12 | Reset recovery | Assert rst_ni, deassert | FIFO accepts write on next cycle |

### Corner Cases

| ID | Description | Stimulus | Expected |
|----|-------------|----------|----------|
| T-20 | Reset mid-operation | Assert rst_ni while half full | Pointers and count reset to 0, data lost |
| T-21 | Back-to-back write then read | No idle between bursts | Correct data, no stalls |
| T-22 | Minimum depth | Parameterize with Depth=2 | All functional requirements still hold |
| T-23 | Fill/drain loop | Write 1, read 1, many iterations | No pointer corruption across wraps |

### Assertions (for RTL)

- `ASSERT_KNOWN` on all outputs: `wr_ready_o`, `rd_valid_o`, `rd_data_o` (when valid), `full_o`, `empty_o`, `count_o`
- `ASSERT_COUNT_RANGE`: `count_q <= Depth`
- `ASSERT_NO_OVERFLOW`: `!(wr_en && count_q == Depth)` — no memory write when full
- `ASSERT_NO_UNDERFLOW`: `!(rd_en && count_q == 0)` — no pointer advance when empty
- `ASSERT_FULL_CONSISTENT`: `full_o == (count_q == Depth)`
- `ASSERT_EMPTY_CONSISTENT`: `empty_o == (count_q == 0)`

### Coverage Points

- `CVR_FULL`: FIFO reaches full
- `CVR_EMPTY`: FIFO reaches empty
- `CVR_SIMULTANEOUS_RW`: read and write handshakes same cycle
- `CVR_WRITE_ATTEMPT_FULL`: wr_valid asserted while full (stall observed)
- `CVR_BACK_TO_BACK_WRITE`: consecutive write handshakes, no gap
- `CVR_BACK_TO_BACK_READ`: consecutive read handshakes, no gap
