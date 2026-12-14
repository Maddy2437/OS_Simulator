#include "memory/PagingExperiment.hpp"
#include "process/ProcessManager.hpp"
#include <charconv>
#include <istream>
#include <limits>
#include <set>
#include <sstream>
#include <stdexcept>

namespace kernelx {
namespace {
template<class T>
T decimal(const std::string& token) {
    T value{};
    const auto end = token.data() + token.size();
    const auto [pos, error] = std::from_chars(token.data(), end, value);
    if (error != std::errc{} || pos != end) throw std::invalid_argument("invalid trace integer");
    return value;
}

void issue(MemoryManager& memory, const PageReference& r) {
    switch (r.access) {
    case AccessType::Read: (void)memory.read(r.pid, r.address); break;
    case AccessType::Write: (void)memory.write(r.pid, r.address); break;
    case AccessType::Execute: (void)memory.execute(r.pid, r.address); break;
    }
}
} // namespace

ReferenceTrace read_trace(std::istream& input) {
    ReferenceTrace trace;
    std::string line;
    while (std::getline(input, line)) {
        std::istringstream fields(line);
        std::string sequence, pid, address, mode, extra;
        if (!(fields >> sequence)) continue;
        if (!(fields >> pid >> address >> mode) || (fields >> extra) ||
            (mode != "R" && mode != "W" && mode != "X")) {
            throw std::invalid_argument("expected sequence PID byte_address R|W|X");
        }
        trace.push_back({decimal<std::uint64_t>(sequence), ProcessId{decimal<int>(pid)},
                         VirtualAddress{decimal<std::uint64_t>(address)}, mode == "R" ? AccessType::Read :
                         mode == "W" ? AccessType::Write : AccessType::Execute});
    }
    if (!input.eof()) throw std::runtime_error("could not read reference trace");
    validate_trace(trace);
    return trace;
}

ReferenceTrace page_trace(const std::vector<std::uint64_t>& pages, std::uint64_t page_size) {
    if (!page_size) throw std::invalid_argument("missing page size");
    ReferenceTrace result;
    for (auto page : pages) {
        if (page > std::numeric_limits<std::uint64_t>::max() / page_size) {
            throw std::overflow_error("page address overflow");
        }
        result.push_back({result.size() + 1, ProcessId{1}, VirtualAddress{page * page_size}});
    }
    return result;
}

ReferenceTrace belady_trace(std::uint64_t page_size) {
    return page_trace({1, 2, 3, 4, 1, 2, 5, 1, 2, 3, 4, 5}, page_size);
}

PagingRun run_trace(const ReferenceTrace& trace, MemoryConfig config) {
    config.validate();
    validate_trace(trace);
    if (static_cast<std::uint64_t>(trace.size()) >= static_cast<std::uint64_t>(std::numeric_limits<Tick>::max())) {
        throw std::length_error("trace exceeds simulation time");
    }
    std::set<ProcessId> processes;
    for (const auto& r : trace) {
        if (static_cast<std::uint64_t>(r.address) >= config.max_virtual_bytes) {
            throw std::out_of_range("reference outside virtual address space");
        }
        processes.insert(r.pid);
    }
    if (!processes.empty() && static_cast<std::size_t>(number(*processes.rbegin())) != processes.size()) {
        throw std::invalid_argument("experiment PIDs must cover 1 through N");
    }

    ProcessManager os{config};
    auto& memory = os.memory();
    for (auto pid : processes) {
        const auto id = os.create({"trace", static_cast<Tick>(trace.size()) + 1});
        if (id != pid) throw std::logic_error("unexpected process identity");
    }
    for (const auto& r : trace) {
        const VirtualPage page{static_cast<std::uint64_t>(r.address) / config.page_size};
        if (!memory.space(r.pid).table().contains(page)) {
            memory.reserve_page(r.pid, page, {true, true, true});
        }
    }
    memory.prepare_trace(trace);
    for (const auto& r : trace) {
        os.pause_at(static_cast<Tick>(r.sequence));
        os.run();
        issue(memory, r);
    }
    memory.finish_trace();
    // Drain the last access notices without advancing to process teardown.
    os.pause_at(os.kernel().now());
    os.run();
    return {memory.snapshot(), memory.references(), memory.faults(), os.kernel().history(), memory.details()};
}

std::vector<PagingRun> compare_paging(const ReferenceTrace& trace, MemoryConfig config) {
    std::vector<PagingRun> runs;
    using enum ReplacementAlgorithm;
    for (auto algorithm : {Fifo, Lru, Optimal}) {
        config.replacement = algorithm;
        runs.push_back(run_trace(trace, config));
    }
    return runs;
}
} // namespace kernelx
