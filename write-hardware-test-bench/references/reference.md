# SystemC + Verilator Testbench Quick Reference

Versions assumed: SystemC 3.0.x (IEEE 1666-2023), Verilator 5.x.

## Section 1: SystemC Basics

### Headers & Namespaces

| Header | Effect |
|--------|--------|
| `<systemc>` | Modern. Everything stays in `sc_core` / `sc_dt` — add `using namespace sc_core;` in the .cpp (never in a header) |
| `<systemc.h>` | Legacy. Injects using-directives into the global namespace |

### Core Constructs

| Construct | Syntax | Notes |
|-----------|--------|-------|
| Module declaration | `SC_MODULE(MyTb) { ... };` | Expands to `struct MyTb : sc_module` |
| Simple constructor | `SC_CTOR(MyTb) { ... }` | Declares ctor taking `sc_module_name`. Supports `SC_THREAD`/`SC_METHOD` registration inside. |
| Custom constructor | plain C++ ctor taking `sc_module_name` + extra params | In SystemC 3.0 (IEEE 1666-2023) `SC_HAS_PROCESS` is deprecated and unnecessary — process macros work in any ctor. Only legacy SystemC 2.3 requires `SC_HAS_PROCESS(MyTb);` |
| Sequential thread | `SC_THREAD(run);` | Runs once, uses `wait()` to advance time, must call `sc_stop()` when done |
| Thread sensitivity | `sensitive << clk.posedge_event();` | Place immediately after `SC_THREAD(run);` |
| Combinational method | `SC_METHOD(check);` | Re-triggers on sensitivity list, **no** `wait()` allowed |
| Method sensitivity | `sensitive << sig_a << sig_b;` | Place immediately after `SC_METHOD(check);` |
| Clock | `sc_clock clk{"clk", 10, SC_NS};` | Name, period, unit. 50% duty cycle by default |
| Signal | `sc_signal<uint32_t> data{"data"};` | Named construction required for VCD/FST tracing |
| Start simulation | `sc_start();` | Runs until `sc_stop()` or starvation |
| Timed start | `sc_start(1000, SC_NS);` | Runs for specified duration |
| Stop simulation | `sc_stop();` | Call from `SC_THREAD` when tests complete |
| Current time | `sc_time_stamp()` | Returns `sc_time` object |
| Time literal | `sc_time(10, SC_NS)` | Used with `wait(sc_time(10, SC_NS))` |
| Skip initial trigger | `dont_initialize();` | Place after `SC_METHOD`; prevents call at time 0 |

### Data Types

| Type | Use When | Example |
|------|----------|---------|
| `uint8_t` / `uint16_t` / `uint32_t` / `uint64_t` | Bit width <= 64, no 4-state logic needed, best performance | `sc_signal<uint32_t> data{"data"};` |
| `sc_uint<N>` | Arbitrary bit width, bit selection needed, still 2-state | `sc_signal<sc_uint<12>> addr{"addr"};` |
| `sc_bv<N>` | Wide bit vectors, no arithmetic needed | `sc_bv<256> wide_bus;` |
| `sc_logic` / `sc_lv<N>` | 4-state logic (0, 1, X, Z) needed | `sc_signal<sc_lv<8>> tristate{"tristate"};` |

---

## Section 2: Verilator API

### Model Instantiation

```cpp
#include "Vtop.h"             // Generated header — name matches top-level module
#include "verilated.h"
#include "verilated_fst_sc.h" // For FST tracing in SystemC

auto dut = std::make_unique<Vtop>("dut");
```

### Port Access (C++ flow only)

In pure C++ testbenches (`--cc`), ports map directly to public members:

```cpp
dut->clk = 0;
dut->rst_n = 1;
dut->data_in = 0xDEAD;
uint32_t result = dut->data_out;  // read output
```

In SystemC flow (`--sc`), ports connect via `sc_signal` bindings — see example-testbench.cpp.

### Evaluation

**SystemC flow (`--sc`):** The SystemC kernel manages evaluation automatically via `sc_start()`. Do **not** call `eval()` manually — the kernel handles it.

**C++ flow (`--cc`) — Double-Eval Pattern:**

```cpp
dut->a = 5;
dut->eval();  // First eval: propagate inputs
dut->eval();  // Second eval: settle combinational loops
```

This double-eval is only needed in the pure C++ flow to settle combinational feedback. It does not apply to SystemC testbenches.

### Finalization

```cpp
dut->final();  // MUST call before destruction — flushes coverage, releases resources
```

### Command-Line Plusargs

```cpp
int main(int argc, char** argv) {
    Verilated::commandArgs(argc, argv);  // enables +verilator+... plusargs
    // ...
}
```

### FST Trace Setup (preferred over VCD)

In SystemC flow, use `VerilatedFstSc` which auto-dumps during `sc_start()`:

```cpp
Verilated::traceEverOn(true);  // MUST call before creating trace object

// ... instantiate DUT, bind ports ...

sc_start(SC_ZERO_TIME);       // Verilator 5.x: complete elaboration first,
                              // or trace() aborts at runtime

auto tfp = std::make_unique<VerilatedFstSc>();
dut->trace(tfp.get(), 99);    // 99 = trace depth
tfp->open("trace.fst");

// sc_start() auto-dumps — no manual dump() calls needed

// At end:
tfp->close();
```

For non-SystemC (pure C++) testbenches, use `VerilatedFstC` with manual `tfp->dump(sim_time)` calls.

### Coverage

```cpp
#include "verilated_cov.h"  // required — coveragep() returns incomplete type otherwise

// At end of simulation, AFTER dut->final() (final() flushes the counters):
dut->final();
Verilated::threadContextp()->coveragep()->write("coverage.dat");
```

Enable with `verilator --coverage` (or the `COVERAGE` option of CMake `verilate()`). View with `verilator_coverage --annotate <outdir> --annotate-min 1 coverage.dat` — default `--annotate-min` is 10, which marks points hit fewer than 10 times as uncovered (`%` prefix). Run annotation from the directory containing the RTL sources: source paths in coverage.dat resolve relative to cwd.

### Building

**CMake (default)** — see CMakeLists.txt in this directory for the full working template:

```cmake
set(CMAKE_CXX_STANDARD 17)   # SystemC 3.x hard-requires C++17; builds fail without it
find_package(verilator REQUIRED HINTS $ENV{VERILATOR_ROOT})
add_executable(tb_<block> tb_<block>.cpp)
verilate(tb_<block> SOURCES <block>.sv TOP_MODULE <block>
         SYSTEMC TRACE_FST COVERAGE VERILATOR_ARGS -Wall)
verilator_link_systemc(tb_<block>)
```

- `SYSTEMC` selects `--sc` output mode — `--sc` and `--cc` are mutually exclusive
- `verilator_link_systemc()` finds SystemC via `SYSTEMC_INCLUDE`/`SYSTEMC_LIBDIR`/`SYSTEMC_ROOT` env vars, falling back to the default prefix (e.g. `/opt/homebrew`, `/usr/local`)

**Raw Verilator CLI fallback (no CMake):**

```bash
verilator --sc --exe --trace-fst --coverage -Wall -CFLAGS "-std=c++17" \
    <block>.sv tb_<block>.cpp -o tb_<block>
make -C obj_dir -f V<block>.mk
```

- `-CFLAGS -I` paths are relative to `obj_dir/`, not the project root (e.g. `-CFLAGS "-I../verif/common"` for `verif/common/tb_log.h`)
- Export `SYSTEMC_INCLUDE`/`SYSTEMC_LIBDIR` if SystemC is not in the default prefix

### Gotchas

| Gotcha | Problem | Fix |
|--------|---------|-----|
| Calling `eval()` in SystemC flow | SystemC kernel handles evaluation | Only use `eval()` in pure C++ (`--cc`) testbenches; in SystemC (`--sc`), `sc_start()` manages evaluation |
| `trace()` before elaboration | Verilator 5.x aborts: "trace() is called before sc_core::sc_start()" | Run `sc_start(SC_ZERO_TIME);` before `dut->trace()` |
| C++ standard below 17 | SystemC 3.x `#error`s at compile time | `set(CMAKE_CXX_STANDARD 17)` / `-std=c++17` |
| Missing `verilated_cov.h` | "member access into incomplete type 'VerilatedCovContext'" | Include it wherever `coveragep()` is called |
| Coverage written before `final()` | Counters not yet flushed — undercounts | Call `dut->final()` first, then `coveragep()->write()` |
| Missing `final()` | Resource leaks, incomplete coverage data | Call `dut->final()` before `dut` goes out of scope |
| Trace not enabled | `trace()` silently does nothing | Call `Verilated::traceEverOn(true)` **before** creating `VerilatedFstSc` |
| `contextp()->time()` vs `sc_time_stamp()` | Wrong time value in SystemC context | In SystemC testbenches, use `sc_time_stamp()` |

---

## Section 3: Logging Macro Reference

### Macro Definitions

```cpp
#define TB_LOG(verbosity, msg) \
    SC_REPORT_INFO_VERB(name(), msg, verbosity)

#define TB_LOG_LOW(msg)    TB_LOG(SC_LOW, msg)
#define TB_LOG_MEDIUM(msg) TB_LOG(SC_MEDIUM, msg)
#define TB_LOG_HIGH(msg)   TB_LOG(SC_HIGH, msg)
#define TB_LOG_DEBUG(msg)  TB_LOG(SC_DEBUG, msg)
```

### Message Formatting

`SC_REPORT_INFO_VERB` takes `const char*` for `msg`. Use string formatting, **not** iostream `<<`.

```cpp
// fmt::format (if fmt library available):
TB_LOG_MEDIUM(fmt::format("Driving a=0x{:x} b=0x{:x}", a_val, b_val).c_str());

// std::format (C++20):
TB_LOG_MEDIUM(std::format("Driving a=0x{:x} b=0x{:x}", a_val, b_val).c_str());

// std::ostringstream fallback:
std::ostringstream oss;
oss << "Driving a=0x" << std::hex << a_val << " b=0x" << b_val;
TB_LOG_MEDIUM(oss.str().c_str());
```

### Verbosity Levels

| Level | Value | Use For | Example |
|-------|-------|---------|---------|
| `SC_NONE` | 0 | Suppressed | — |
| `SC_LOW` | 100 | Test pass/fail, phase transitions | `"Reset complete"`, `"ALL TESTS PASSED"` |
| `SC_MEDIUM` | 200 | Stimulus/response, expected vs actual | `"Driving a=0x5 b=0xa"`, `"CHECK: expected=0xf actual=0xf PASS"` |
| `SC_HIGH` | 300 | Signal detail, FSM transitions | `"State: IDLE -> ACTIVE"`, `"handshake: valid=1 ready=0"` |
| `SC_FULL` | 400 | Detailed internal state | `"Scoreboard queue depth: 5"` |
| `SC_DEBUG` | 500 | Every cycle, raw values | `"cycle 42: clk=1 rst_n=1 a=0x5 b=0xa sum=0xf"` |

### Runtime Control

```cpp
// Set global verbosity threshold
sc_report_handler::set_verbosity_level(SC_HIGH);

// Silence a specific block
sc_report_handler::set_actions("tb.driver", SC_INFO, SC_DO_NOTHING);

// Enable debug for one block while others stay quiet
sc_report_handler::set_verbosity_level(SC_LOW);
sc_report_handler::set_actions("tb.monitor", SC_INFO, SC_DISPLAY);
```

**Command-line verbosity:** SystemC has no built-in CLI parsing — no `--sc_verbosity` flag exists. Parse a `+verbosity=<LEVEL>` plusarg yourself in `sc_main` and feed the result to `set_verbosity_level()` (see `parse_verbosity()` in example-testbench.cpp).
