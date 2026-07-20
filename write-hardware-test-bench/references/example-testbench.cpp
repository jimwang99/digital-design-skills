// =============================================================================
// example-testbench.cpp — SystemC testbench for a 4-bit adder (Vadder)
//
// This file is a fully annotated reference testbench demonstrating the
// canonical structure for Verilator + SystemC verification.  It tests a
// combinational 4-bit adder with ports: clk, rst_n, a[3:0], b[3:0], sum[4:0]
// (see adder.sv in this directory).
//
// Build & run (CMake — see CMakeLists.txt in this directory):
//   cmake -B build
//   cmake --build build
//   ./build/tb_adder                    # default verbosity (SC_MEDIUM)
//   ./build/tb_adder +verbosity=DEBUG   # every-cycle detail
// =============================================================================

// ---------------------------------------------------------------------------
// Includes — ordered per Google C++ Style adapted for Verilator:
//   1. Verilator model header (the DUT)
//   2. Verilator infrastructure
//   3. SystemC
//   4. C++ standard library
//
// <systemc> (no .h) keeps everything inside namespace sc_core.  A
// using-directive is acceptable in a .cpp file — never in a header.
// ---------------------------------------------------------------------------
#include "Vadder.h"

#include "verilated.h"
#include "verilated_cov.h"     // VerilatedCovContext — required for coverage write
#include "verilated_fst_sc.h"  // FST tracing in the SystemC flow

#include <systemc>

#include <cstdint>
#include <cstring>
#include <memory>
#include <queue>
#include <sstream>
#include <string>

using namespace sc_core;

// ---------------------------------------------------------------------------
// Logging macros — thin wrappers around SC_REPORT_INFO_VERB.
// SC_REPORT takes a const char*, so callers build strings with ostringstream
// and pass .str().c_str().  The verbosity parameter lets us control noise:
//   SC_LOW    — always visible (summaries, final pass/fail)
//   SC_MEDIUM — per-transaction messages (default visibility)
//   SC_HIGH   — detailed internal state
//   SC_DEBUG  — extremely verbose (enable with +verbosity=DEBUG)
// ---------------------------------------------------------------------------
#define TB_LOG(verbosity, msg) SC_REPORT_INFO_VERB(name(), msg, verbosity)
#define TB_LOG_LOW(msg)    TB_LOG(SC_LOW, msg)
#define TB_LOG_MEDIUM(msg) TB_LOG(SC_MEDIUM, msg)
#define TB_LOG_HIGH(msg)   TB_LOG(SC_HIGH, msg)
#define TB_LOG_DEBUG(msg)  TB_LOG(SC_DEBUG, msg)

// ---------------------------------------------------------------------------
// Runtime verbosity control — SystemC has NO built-in command-line parsing.
// We parse a +verbosity=<LEVEL> plusarg ourselves in sc_main.
// ---------------------------------------------------------------------------
static sc_verbosity parse_verbosity(int argc, char* argv[]) {
    for (int i = 1; i < argc; ++i) {
        if (std::strncmp(argv[i], "+verbosity=", 11) != 0) continue;
        const std::string level{argv[i] + 11};
        if (level == "LOW")    return SC_LOW;
        if (level == "MEDIUM") return SC_MEDIUM;
        if (level == "HIGH")   return SC_HIGH;
        if (level == "FULL")   return SC_FULL;
        if (level == "DEBUG")  return SC_DEBUG;
        SC_REPORT_WARNING("tb", ("Unknown +verbosity= level: " + level).c_str());
    }
    return SC_MEDIUM;  // default: DRIVE/CHECK messages visible
}

// ---------------------------------------------------------------------------
// ResetGen — dedicated reset thread.
//
// Keeping reset in its own SC_MODULE (rather than inlined in the Driver)
// makes the sequence reusable and extensible: multi-stage resets, mid-test
// reset injection, or per-domain resets all slot in here without touching
// stimulus code.
// ---------------------------------------------------------------------------
SC_MODULE(ResetGen) {
    sc_in<bool> clk;
    sc_out<bool> rst_n;

    SC_CTOR(ResetGen) {
        SC_THREAD(reset_thread);
        sensitive << clk.pos();
    }

    void reset_thread() {
        rst_n.write(false);
        TB_LOG_LOW("Reset asserted");
        wait();  // hold reset for two clock cycles
        wait();
        rst_n.write(true);
        TB_LOG_LOW("Reset released");
    }
};

// ---------------------------------------------------------------------------
// Driver — generates stimulus and feeds expected results to the scoreboard.
//
// The driver owns an SC_THREAD that waits for reset release, then iterates
// through a fixed set of test vectors on the positive edge of clk.  After
// driving each vector it pushes the expected sum into a shared queue so the
// monitor can check it later.
// ---------------------------------------------------------------------------
SC_MODULE(Driver) {
    sc_in<bool> clk;
    sc_in<bool> rst_n;
    sc_out<uint32_t> a;
    sc_out<uint32_t> b;

    // Pointer to the scoreboard queue shared with Monitor.
    // We use a raw pointer here because the queue is owned by sc_main;
    // Driver and Monitor merely reference it during simulation.
    std::queue<uint32_t>* sb_queue;

    SC_CTOR(Driver) : sb_queue(nullptr) {
        SC_THREAD(drive_thread);
        sensitive << clk.pos();
    }

    void drive_thread() {
        // Wait for the dedicated reset generator to release rst_n.
        while (!rst_n.read()) {
            wait();
        }
        wait();  // one cycle of margin after reset release

        // --- Test vectors: {a, b} pairs covering key scenarios. ---
        struct TestVec {
            uint32_t a;
            uint32_t b;
        };
        const TestVec vectors[] = {
            {0x0, 0x0},  // zero + zero — baseline
            {0x1, 0x1},  // small values, no carry
            {0x7, 0x1},  // mid-range, sum fits in 4 bits
            {0x8, 0x8},  // both MSB set — produces carry out
            {0xF, 0xF},  // maximum inputs — largest possible sum (0x1E)
        };

        for (const auto& v : vectors) {
            a.write(v.a);
            b.write(v.b);

            // Expected sum includes the carry bit (5-bit result).
            const uint32_t expected = v.a + v.b;
            sb_queue->push(expected);

            // Log at MEDIUM so it shows with default verbosity.
            std::ostringstream oss;
            oss << "DRIVE: a=0x" << std::hex << v.a
                << " b=0x" << v.b
                << " expected_sum=0x" << expected;
            TB_LOG_MEDIUM(oss.str().c_str());

            wait();  // advance one clock cycle before next vector
        }

        // Allow the monitor time to sample the last output.
        wait();
        wait();

        // End simulation — sc_stop() is the clean way to finish.
        sc_stop();
    }
};

// ---------------------------------------------------------------------------
// Monitor — samples DUT outputs and compares against the scoreboard.
//
// Samples on the negative edge of clk so that combinational outputs have
// settled after the positive-edge stimulus.  This half-cycle offset is a
// common verification pattern to avoid races.
// ---------------------------------------------------------------------------
SC_MODULE(Monitor) {
    sc_in<bool> clk;
    sc_in<bool> rst_n;
    sc_in<uint32_t> sum;

    std::queue<uint32_t>* sb_queue;
    int pass_count;
    int fail_count;

    SC_CTOR(Monitor) : sb_queue(nullptr), pass_count(0), fail_count(0) {
        SC_THREAD(monitor_thread);
        sensitive << clk.neg();  // sample on negedge — outputs are stable
    }

    void monitor_thread() {
        // Wait until reset is released before checking anything.
        while (!rst_n.read()) {
            wait();
        }
        // One extra cycle so the first driven data has propagated.
        wait();

        while (true) {
            if (sb_queue->empty()) {
                wait();
                continue;
            }

            const uint32_t expected = sb_queue->front();
            sb_queue->pop();
            const uint32_t actual = sum.read();

            const bool ok = (expected == actual);
            if (ok) {
                ++pass_count;
            } else {
                ++fail_count;
            }

            std::ostringstream oss;
            oss << "CHECK: expected=0x" << std::hex << expected
                << " actual=0x" << actual
                << (ok ? " PASS" : " **FAIL**");
            TB_LOG_MEDIUM(oss.str().c_str());

            wait();
        }
    }

    // Called from sc_main after sc_start returns to print the summary.
    void report() const {
        std::ostringstream oss;
        oss << "SUMMARY: " << pass_count << " passed, "
            << fail_count << " failed, "
            << (pass_count + fail_count) << " total";
        // Use SC_LOW so the summary is always printed.
        SC_REPORT_INFO_VERB("Monitor", oss.str().c_str(), SC_LOW);
    }
};

// ---------------------------------------------------------------------------
// sc_main — top-level entry point.
//
// Responsibilities:
//   1. Initialize Verilator and SystemC runtime
//   2. Instantiate DUT, clock, signals, ResetGen, Driver, Monitor
//   3. Bind ports
//   4. Elaborate, then set up FST waveform tracing
//   5. Run simulation
//   6. Report results and clean up
// ---------------------------------------------------------------------------
int sc_main(int argc, char* argv[]) {
    // Let Verilator parse its own plusargs (e.g. +verilator+rand+reset+2).
    Verilated::commandArgs(argc, argv);

    // Enable tracing infrastructure before any model is constructed.
    Verilated::traceEverOn(true);

    // Default SC_MEDIUM shows DRIVE/CHECK; override with +verbosity=<LEVEL>.
    sc_report_handler::set_verbosity_level(parse_verbosity(argc, argv));

    // --- DUT instantiation (unique_ptr — no manual delete needed) ---
    auto dut = std::make_unique<Vadder>("dut");

    // --- Clock and signals — names matter for waveform readability ---
    sc_clock clk{"clk", 10, SC_NS};           // 100 MHz, 50% duty cycle
    sc_signal<bool>     rst_n{"rst_n"};
    sc_signal<uint32_t> a{"a"};
    sc_signal<uint32_t> b{"b"};
    sc_signal<uint32_t> sum{"sum"};

    // --- Bind DUT ports to signals ---
    dut->clk(clk);
    dut->rst_n(rst_n);
    dut->a(a);
    dut->b(b);
    dut->sum(sum);

    // --- Scoreboard queue: shared between Driver and Monitor ---
    std::queue<uint32_t> sb_queue;

    // --- Reset generator (dedicated reset thread) ---
    ResetGen rst_gen{"rst_gen"};
    rst_gen.clk(clk);
    rst_gen.rst_n(rst_n);

    // --- Driver ---
    Driver drv{"drv"};
    drv.clk(clk);
    drv.rst_n(rst_n);
    drv.a(a);
    drv.b(b);
    drv.sb_queue = &sb_queue;

    // --- Monitor ---
    Monitor mon{"mon"};
    mon.clk(clk);
    mon.rst_n(rst_n);
    mon.sum(sum);
    mon.sb_queue = &sb_queue;

    // --- Complete elaboration BEFORE trace setup ---
    // Verilator 5.x registers the model's SystemC processes during
    // elaboration; calling trace() earlier aborts with
    // "trace() is called before sc_core::sc_start()".
    sc_start(SC_ZERO_TIME);

    // --- FST tracing setup (VerilatedFstSc auto-dumps in SystemC flow) ---
    auto tfp = std::make_unique<VerilatedFstSc>();
    dut->trace(tfp.get(), 99);           // 99 levels of hierarchy
    tfp->open("tb_adder.fst");

    // --- Run simulation until sc_stop() is called by the Driver ---
    sc_start();

    // --- Post-simulation cleanup ---
    dut->final();       // Runs RTL final blocks and flushes coverage counters
    tfp->close();       // Flush and close the waveform file

    // Write coverage data — AFTER final(), which flushes the counters.
    Verilated::threadContextp()->coveragep()->write("coverage.dat");

    // Print pass/fail summary and derive exit code.
    mon.report();
    return (mon.fail_count == 0) ? 0 : 1;
}
