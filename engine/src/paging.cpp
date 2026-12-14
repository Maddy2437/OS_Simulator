#include "memory/PagingExperiment.hpp"
#include "process/ProcessManager.hpp"
#include <charconv>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>

namespace {
using namespace kernelx;
using enum ReplacementAlgorithm;

std::string page_name(FrameOwner page) {
    return "P" + std::to_string(number(page.pid)) + "/" + std::to_string(static_cast<std::uint64_t>(page.vpn));
}

std::string frame_list(const std::map<FrameId, FrameOwner>& owners) {
    std::ostringstream out;
    out << '[';
    for (const auto& [frame, page] : owners) {
        if (frame != FrameId{0}) out << ',';
        out << page_name(page);
    }
    out << ']';
    return out.str();
}

std::string_view lookup(TlbOutcome outcome) {
    if (outcome == TlbOutcome::Bypass) return "off";
    return outcome == TlbOutcome::Miss ? "miss" : "hit";
}

void report(const PagingRun& run, bool steps = true) {
    const auto& s = run.final_state.performance;
    const auto& config = run.final_state.config;
    std::cout << '\n' << to_string(config.replacement) << " frames=" << config.frame_count()
              << " references=" << s.page_references << " faults=" << s.page_faults
              << " hits=" << s.page_hits << " rate=" << std::fixed << std::setprecision(4) << s.fault_rate()
              << " loads=" << s.loads << " evictions=" << s.evictions << " write-backs=" << s.write_backs
              << " free=" << s.free_frames << " occupied=" << s.occupied_frames << '\n'
              << "TLB capacity=" << config.tlb_capacity << " lookups=" << s.tlb.lookups
              << " hits=" << s.tlb.hits << " misses=" << s.tlb.misses << " hit-ratio=" << s.tlb.hit_ratio()
              << " miss-ratio=" << s.tlb.miss_ratio() << " evictions=" << s.tlb.evictions
              << " invalidations=" << s.tlb.invalidations << '\n';
    if (!steps) return;
    // Apply only recorded frame changes. Trace experiments start empty and fill lowest PFNs first.
    std::map<FrameId, FrameOwner> owners;
    std::cout << "tick | PID/VPN | op | before | page | victim (* dirty) | after | TLB | PA\n";
    for (const auto& r : run.references) {
        const auto& a = r.result;
        const FrameOwner page{a.pid, a.vpn};
        const char mode = a.access == AccessType::Read ? 'R' : a.access == AccessType::Write ? 'W' : 'X';
        std::cout << a.at << " | " << page_name(page) << " | " << mode << " | " << frame_list(owners)
                  << " | " << (r.initial == TranslationStatus::Success ? "hit" : "fault") << " | ";
        if (r.replacement) {
            const auto& change = *r.replacement;
            if (owners.at(change.victim.frame) != change.victim.page || a.frame != change.victim.frame) {
                throw std::logic_error("inconsistent eviction history");
            }
            std::cout << page_name(change.victim.page) << (change.dirty ? "*" : "");
        } else std::cout << '-';
        if (a.physical) owners.insert_or_assign(*a.frame, page);
        std::cout << " | " << frame_list(owners) << " | " << lookup(r.tlb) << " | ";
        if (a.physical) std::cout << static_cast<std::uint64_t>(*a.physical);
        else std::cout << to_string(a.status);
        std::cout << '\n';
    }
    if (owners != run.final_state.physical.owners) throw std::logic_error("inconsistent final frames");
}

void belady(MemoryConfig config, bool steps) {
    const auto trace = belady_trace(config.page_size);
    for (auto frames : {3u, 4u}) {
        config.physical_bytes = frames * config.page_size;
        for (const auto& run : compare_paging(trace, config)) report(run, steps);
    }
    std::cout << "\nFIFO hits leave load order unchanged. With four frames, loading page 5"
                 " evicts page 1 just before it is needed again.\n";
}

void demo(MemoryConfig config) {
    config.replacement = Fifo;
    config.physical_bytes = 2 * config.page_size;
    ProcessManager os{config};
    auto& m = os.memory();
    auto p = os.create({"first", 20});
    auto q = os.create({"peer", 20});
    const VirtualPage vpn{2};
    const VirtualAddress address{554};
    for (auto pid : {p, q}) {
        if (!m.allocate_page(pid, vpn).frame) throw std::logic_error("demo allocation failed");
    }
    const auto show = [&](ProcessId pid) {
        auto result = m.read(pid, address);
        std::cout << " P" << number(pid) << " VA=" << static_cast<std::uint64_t>(address)
                  << " PA=" << static_cast<std::uint64_t>(result.physical.value())
                  << " TLB=" << lookup(m.references().back().tlb) << '\n';
    };
    std::cout << "A  Repeated translation\n";
    show(p);
    show(p);
    std::cout << "B  Same VPN in two spaces\n";
    show(q);
    show(p);
    std::cout << "C  Evict the first mapping and reload it\n";
    m.reserve_page(q, VirtualPage{3});
    (void)m.read(q, VirtualAddress{768});
    show(p);
    std::cout << "D-F  Same references under FIFO, LRU and offline Optimal\n";
    for (const auto& run : compare_paging(page_trace({1, 2, 1, 3, 1, 2}, config.page_size), config)) report(run);
    std::cout << "G-H  Dirty write-back and frame reuse\n";
    auto trace = page_trace({1, 1, 2, 3}, config.page_size);
    trace[1].access = AccessType::Write;
    report(run_trace(trace, config));
    std::cout << "I  Belady comparison\n";
    belady(config, false);
    std::cout << "J  Terminate P" << number(p) << '\n';
    os.terminate(p);
    std::cout << " live space=" << std::boolalpha << m.has_space(p) << " TLB entries=" << m.tlb().size()
              << " frames=" << m.performance().occupied_frames << '\n';
    os.run();
}

template<class T>
T integer(std::string_view token) {
    T value{};
    const auto end = token.data() + token.size();
    const auto [ptr, error] = std::from_chars(token.data(), end, value);
    if (error != std::errc{} || ptr != end) throw std::invalid_argument("expected an unsigned decimal integer");
    return value;
}

ReferenceTrace parse_pages(std::string_view text, std::uint64_t page_size) {
    std::vector<std::uint64_t> pages;
    for (;;) {
        const auto comma = text.find(',');
        pages.push_back(integer<std::uint64_t>(text.substr(0, comma)));
        if (comma == text.npos) break;
        text.remove_prefix(comma + 1);
    }
    return page_trace(pages, page_size);
}
} // namespace

int main(int argc, char** argv) try {
    using namespace kernelx;
    MemoryConfig config;
    config.tlb_capacity = 4;
    config.physical_bytes = 3 * config.page_size;
    const std::string_view mode = argc > 1 ? argv[1] : "--demo";
    if (mode == "--help") {
        std::cout << "kernelx_paging --demo | --belady | (--trace VPN,VPN,... | --file PATH)"
                     " [--frames N] [--tlb N] [--policy all|fifo|lru|optimal]\n";
        return 0;
    }
    if (mode == "--demo" && argc <= 2) { demo(config); return 0; }
    if (mode == "--belady" && argc == 2) { belady(config, true); return 0; }
    if (argc < 3 || (mode != "--trace" && mode != "--file")) throw std::invalid_argument("see --help");
    ReferenceTrace trace;
    if (mode == "--trace") trace = parse_pages(argv[2], config.page_size);
    else {
        std::ifstream input(argv[2]);
        if (!input) throw std::invalid_argument("cannot open trace file");
        trace = read_trace(input);
    }
    std::string_view policy = "all";
    for (int i = 3; i < argc; i += 2) {
        if (i + 1 == argc) throw std::invalid_argument("missing option value");
        const std::string_view option = argv[i], value = argv[i + 1];
        if (option == "--tlb") config.tlb_capacity = integer<std::size_t>(value);
        else if (option == "--frames") {
            const auto n = integer<std::uint64_t>(value);
            if (n > std::numeric_limits<std::uint64_t>::max() / config.page_size) {
                throw std::overflow_error("physical size overflow");
            }
            config.physical_bytes = n * config.page_size;
        } else if (option == "--policy") policy = value;
        else throw std::invalid_argument("unknown option");
    }
    if (policy == "all") {
        for (const auto& run : compare_paging(trace, config)) report(run);
    } else {
        if (policy == "fifo") config.replacement = ReplacementAlgorithm::Fifo;
        else if (policy == "lru") config.replacement = ReplacementAlgorithm::Lru;
        else if (policy == "optimal") config.replacement = ReplacementAlgorithm::Optimal;
        else throw std::invalid_argument("unknown policy");
        report(run_trace(trace, config));
    }
    return 0;
} catch (const std::exception& e) {
    std::cerr << "kernelx_paging: " << e.what() << '\n';
    return 1;
}
