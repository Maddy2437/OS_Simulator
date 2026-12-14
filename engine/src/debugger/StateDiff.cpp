#include "debugger/StateDiff.hpp"

namespace kernelx {
namespace {
template<class K, class T>
MapChanges<K, T> changed(const std::map<K, T>& a, const std::map<K, T>& b) {
    MapChanges<K, T> result;
    for (const auto& [key, value] : a) {
        const auto it = b.find(key);
        if (it == b.end()) result[key] = {value, {}};
        else if (it->second != value) result[key] = {value, it->second};
    }
    for (const auto& [key, value] : b) {
        if (!a.contains(key)) result[key] = {{}, value};
    }
    return result;
}

template<class T, class Container>
SequenceDiff<T> tails(const Container& a, const Container& b) {
    SequenceDiff<T> result;
    auto& n = result.common;
    while (n < a.size() && n < b.size() && a.at(n) == b.at(n)) ++n;
    for (auto i = n; i < a.size(); ++i) result.removed.push_back(a.at(i));
    for (auto i = n; i < b.size(); ++i) result.added.push_back(b.at(i));
    return result;
}

auto pages(const MemorySnapshot& v) {
    std::map<FrameOwner, PageTableEntry> result;
    for (const auto& s : v.spaces) {
        for (const auto& [vpn, entry] : s.entries) result.emplace(FrameOwner{s.pid, vpn}, entry);
    }
    return result;
}

auto lines(const MemorySnapshot& v) {
    std::map<FrameOwner, TlbEntry> result;
    for (const auto& line : v.translations) result.emplace(line.page, line);
    return result;
}
GanttChart chart(const SimulationSnapshot& state) {
    const auto& cpu = state.cpu;
    return gantt_chart(state.kernel.state.now, state.kernel.events.values(), cpu.slices.values(),
                       cpu.running ? std::optional<Tick>{cpu.started_at} : std::nullopt, cpu.running);
}
} // namespace

StateDiff compare_states(const SimulationSnapshot& a, const SimulationSnapshot& b) {
    StateDiff d{};
    d.identical = &a == &b || a == b;
    d.kernel = {a.kernel.state, b.kernel.state};
    d.last_issued = {a.kernel.last_issued, b.kernel.last_issued};
    d.ready = {a.ready, b.ready};
    d.running = {a.cpu.running, b.cpu.running};
    d.target = {a.cpu.target, b.cpu.target};
    const auto& first = a.memory.view;
    const auto& second = b.memory.view;
    d.performance = {first.performance, second.performance};
    d.statistics = {first.statistics, second.statistics};
    d.optimal_cursor = {a.memory.replacement.cursor, b.memory.replacement.cursor};
    // Use the native chart builder, including ongoing slices and incomplete switches.
    const auto before = chart(a);
    d.switches = {before.switches, before.switches};
    if (d.identical) {
        d.segments.common = before.segments.size();
        d.decisions.common = a.cpu.decisions.size();
        d.faults.common = a.memory.faults.size();
        return d;
    }
    const auto after = chart(b);
    d.switches.after = after.switches;
    d.segments = tails<GanttSegment>(before.segments, after.segments);
    d.decisions = tails<Decision>(a.cpu.decisions, b.cpu.decisions);
    d.processes = changed(a.processes, b.processes);
    for (const auto& [pid, edit] : d.processes) {
        if (!edit.before) d.created.push_back(pid);
        if (!edit.after) d.removed.push_back(pid);
        if (edit.after && edit.after->state == ProcessState::Terminated &&
            (!edit.before || edit.before->state != ProcessState::Terminated)) d.terminated.push_back(pid);
    }
    d.frames = changed(first.physical.owners, second.physical.owners);
    d.pages = changed(pages(first), pages(second));
    d.translations = changed(lines(first), lines(second));
    d.residency = changed(a.memory.replacement.ages, b.memory.replacement.ages);
    d.faults = tails<PageFault>(a.memory.faults, b.memory.faults);
    return d;
}
} // namespace kernelx
