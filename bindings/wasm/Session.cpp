#include "Views.hpp"
#include "memory/PagingExperiment.hpp"
#include <emscripten/bind.h>
#include <cmath>

namespace kernelx::web {
namespace {
void require_object(const JS& value) {
    if (value.isNull() || value.typeOf().as<std::string>() != "object")
        throw std::invalid_argument("Expected a request object");
}
int integer(const JS& input, const char* field, int low = 0, int high = 1'000'000) {
    const auto v = input[field];
    if (v.typeOf().as<std::string>() == "number") {
        const auto n = v.as<double>();
        if (n >= low && n <= high && std::trunc(n) == n) return static_cast<int>(n);
    }
    throw std::invalid_argument(std::string(field) + " must be an integer from " +
        std::to_string(low) + " to " + std::to_string(high));
}
int array_size(const JS& value, int minimum, int maximum) {
    if (!JS::global("Array").call<bool>("isArray", value))
        throw std::invalid_argument("Expected an array");
    return integer(value, "length", minimum, maximum);
}
std::string text(const JS& input, const char* key) {
    const auto v = input[key];
    if (v.typeOf().as<std::string>() != "string") throw std::invalid_argument(key);
    const auto value = v.as<std::string>();
    if (value.empty() || value.size() > 80) throw std::invalid_argument(key);
    return value;
}
AccessType mode(const JS& input) {
    const auto s = text(input, "access");
    if (s == "Read") return AccessType::Read;
    if (s == "Write") return AccessType::Write;
    if (s == "Execute") return AccessType::Execute;
    throw std::invalid_argument("Expected Read, Write or Execute");
}
constexpr std::array policies{ReplacementAlgorithm::Fifo, ReplacementAlgorithm::Lru, ReplacementAlgorithm::Optimal};
template<class Range> auto choice(const JS& input, const char* field, const Range& options) {
    const auto name = text(input, field);
    for (auto value : options) if (name == to_string(value)) return value;
    throw std::invalid_argument(std::string("Unknown ") + field);
}
JS capabilities() {
    auto label = [](auto item) { return js(to_string(item)); };
    return object({{"version", js(1)}, {"algorithms", list(algorithms, label)}, {"policies", list(policies, label)},
                   {"processes", js(true)}, {"scheduling", js(true)}, {"memory", js(true)}, {"events", js(true)},
                   {"debugger", js(true)}, {"branches", js(true)}, {"comparison", js(true)}});
}

std::unique_ptr<DebuggerController> load(const JS& input, int preview) {
    require_object(input);
    MemoryConfig cfg;
    cfg.physical_bytes = static_cast<unsigned>(integer(input, "frames", 1, 64)) * cfg.page_size;
    cfg.tlb_capacity = static_cast<unsigned>(integer(input, "tlb", 1, 32));
    cfg.replacement = choice(input, "policy", policies);
    ProcessManager os{Scheduler{choice(input, "algorithm", algorithms), integer(input, "quantum", 1, 100)},
                      integer(input, "overhead", 0, 20), cfg};
    const auto jobs = input["jobs"];
    const int n = array_size(jobs, 1, 12);
    for (int i = 0; i < n; ++i) {
        const auto j = jobs[i];
        require_object(j);
        ProcessConfig program{text(j, "name"), integer(j, "burst", 1, 100), integer(j, "priority", -99, 99)};
        if (const auto after = integer(j, "ioAfter", 0, 99))
            program.io = IoPlan{after, integer(j, "ioDuration", 1, 100)};
        os.create(std::move(program), integer(j, "arrival", 0, 1000));
    }
    auto& vm = os.memory();
    const auto commands = input["accesses"];
    const int size = array_size(commands, 0, 100);
    ReferenceTrace trace;
    Tick last = 0;
    for (int i = 0; i < size; ++i) {
        const auto op = commands[i];
        require_object(op);
        const ProcessId pid{integer(op, "pid", 1, n)};
        const Tick at = integer(op, "at", 0, 1000);
        if (at < last) throw std::invalid_argument("Order references by tick");
        last = at;
        const auto raw = static_cast<unsigned>(integer(op, "address", 0, 65535));
        const VirtualPage vpn{raw / cfg.page_size};
        if (!vm.space(pid).table().contains(vpn)) vm.reserve_page(pid, vpn);
        trace.push_back({trace.size() + 1, pid, VirtualAddress{raw}, mode(op)});
    }
    if (cfg.replacement == ReplacementAlgorithm::Optimal) vm.prepare_trace(trace);
    for (int i = 0; i < size; ++i) {
        const auto& r = trace.at(static_cast<unsigned>(i));
        vm.schedule_access(integer(commands[i], "at"), r.pid, r.address, r.access);
    }
    auto result = std::make_unique<DebuggerController>(os, text(input, "name"), 25);
    if (preview > 0) result->run_until_time(preview);
    return result;
}

JS comparison(const ProcessManager& os, int quantum) {
    Workload jobs;
    for (const auto& [pid, pcb] : os.table().entries()) {
        const auto& p = pcb.program;
        jobs.push_back({pcb.arrival, p.burst, p.priority, p.io});
    }
    return list(compare(jobs, {quantum, os.cpu().overhead()}), [](const auto& r) {
        auto result = metrics(r.metrics);
        result.set("algorithm", js(to_string(r.algorithm)));
        return result;
    });
}
JS belady() {
    auto rows = JS::array();
    unsigned i = 0;
    for (const auto frames : {3u, 4u}) {
        MemoryConfig cfg;
        cfg.physical_bytes = frames * cfg.page_size;
        cfg.tlb_capacity = 4;
        for (const auto& run : compare_paging(belady_trace(cfg.page_size), cfg)) {
            const auto& m = run.final_state;
            rows.set(i++, object({{"policy", js(to_string(m.config.replacement))}, {"frames", js(frames)},
                                  {"faults", js(m.performance.page_faults)}, {"references", list(run.references, reference)}}));
        }
    }
    return rows;
}

// A probe is isolated from the recorded future. It uses the live image, including cache and dirty bits.
JS probe(const DebuggerController& d, const JS& input) {
    auto copy = StateCodec::restore(StateCodec::capture(d.simulation()));
    auto& vm = copy->memory();
    if (vm.config().replacement == ReplacementAlgorithm::Optimal)
        throw std::invalid_argument("Optimal requires its predefined trace. Choose FIFO or LRU to probe.");
    const ProcessId pid{integer(input, "pid", 1, 32)};
    const VirtualAddress va{static_cast<unsigned>(integer(input, "address", 0, 1'000'000))};
    switch (mode(input)) {
    case AccessType::Read: (void)vm.read(pid, va); break;
    case AccessType::Write: (void)vm.write(pid, va); break;
    case AccessType::Execute: (void)vm.execute(pid, va); break;
    }
    return reference(vm.references().back());
}

class Session {
    std::unique_ptr<DebuggerController> debugger_;
    int quantum_ = 2;

    JS dispatch(const std::string& op, const JS& input) {
        if (op == "capabilities") return capabilities();
        require_object(input);
        if (op == "load") {
            debugger_ = load(input["scenario"], integer(input, "preview"));
            quantum_ = integer(input["scenario"], "quantum", 1, 100);
            return view(*debugger_, 0);
        }
        if (!debugger_) throw std::invalid_argument("Load a scenario first");
        auto& d = *debugger_;
        const auto previous = d.active_branch();
        const auto offset = count(d.history().end());
        const auto id = [&](const char* key) { return static_cast<unsigned>(integer(input, key, 1)); };
        if (op == "compare") return comparison(d.simulation(), quantum_);
        if (op == "belady") return belady();
        if (op == "probe") return probe(d, input);
        if (op == "diff") return diff(d, SnapshotId{id("a")}, SnapshotId{id("b")});
        if (op == "state") return view(d, 0);
        if (op == "advance") {
            int steps = integer(input, "steps", 1, 512);
            while (steps-- && d.step_forward()) {}
        } else if (op == "back") d.step_backward();
        else if (op == "seek") d.seek(EventPosition{static_cast<unsigned>(integer(input, "position"))});
        else if (op == "time") d.seek_time(integer(input, "time"));
        else if (op == "checkpoint") {
            if (d.snapshots().list().size() >= 1000) throw std::invalid_argument("Checkpoint limit reached");
            d.checkpoint();
        } else if (op == "restore") d.restore(SnapshotId{id("id")});
        else if (op == "select") d.select_branch(BranchId{id("id")});
        else if (op == "fork") {
            if (d.branches().size() >= 12) throw std::invalid_argument("Branch limit reached. Reset to start over.");
            d.branch(text(input, "name"), AddJob{{"extra", integer(input, "burst", 1, 100)}});
        } else throw std::invalid_argument("Unknown command");
        return view(d, previous == d.active_branch() ? offset : 0);
    }
public:
    JS request(const std::string& op, const JS& input) {
        try {
            return object({{"ok", js(true)}, {"value", dispatch(op, input)}});
        } catch (const std::exception& e) {
            const bool invalid = dynamic_cast<const std::invalid_argument*>(&e) || dynamic_cast<const std::out_of_range*>(&e);
            return object({{"ok", js(false)}, {"code", js(invalid ? "INVALID_INPUT" : "ENGINE")},
                           {"message", js(e.what())}});
        }
    }
};
} // namespace
EMSCRIPTEN_BINDINGS(kernelx) {
    emscripten::class_<Session>("Session").constructor<>().function("request", &Session::request);
}
} // namespace kernelx::web
