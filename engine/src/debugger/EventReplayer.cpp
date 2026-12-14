#include "debugger/ExecutionHistory.hpp"
#include <stdexcept>

namespace kernelx {
namespace {
std::optional<ProcessId> subject(const Payload& payload) {
    return std::visit([](const auto& data) -> std::optional<ProcessId> {
        if constexpr (requires { data.pid; }) return ProcessId{data.pid};
        if constexpr (requires { data.subject; }) return data.subject;
        return {};
    }, payload);
}
} // namespace

HistoryEntry EventReplayer::execute(ProcessManager& os, BranchId origin) {
    std::vector<std::size_t> sizes;
    sizes.reserve(os.table().size());
    for (const auto& [pid, pcb] : os.table().entries()) sizes.push_back(pcb.transitions.size());
    const auto decisions = os.scheduler() ? os.scheduler()->decisions().size() : 0;
    const auto slices = os.cpu().slices().size();
    const auto index = os.kernel().log().size();
    if (!os.step()) throw std::logic_error("no pending event to replay");
    const auto record = os.kernel().log().at(index);
    HistoryEntry row{origin, EventPosition{record.order}, record.event, record.outcome,
                     subject(record.event.payload()), {}, {}, {}, {}};
    if (const auto* e = std::get_if<MemoryEvent>(&record.event.payload())) row.memory = os.memory().detail(*e);
    for (const auto& [pid, pcb] : os.table().entries()) {
        const auto slot = static_cast<std::size_t>(number(pid) - 1);
        const auto start = slot < sizes.size() ? sizes[slot] : 0;
        for (auto i = start; i < pcb.transitions.size(); ++i) row.transitions.push_back({pid, pcb.transitions[i]});
    }
    if (os.scheduler()) {
        const auto& values = os.scheduler()->decisions();
        row.decisions.assign(values.begin() + static_cast<std::ptrdiff_t>(decisions), values.end());
    }
    const auto& closed = os.cpu().slices();
    row.closed_slices.assign(closed.begin() + static_cast<std::ptrdiff_t>(slices), closed.end());
    return row;
}

void EventReplayer::replay(ProcessManager& os, const HistoryEntry& expected) {
    if (execute(os, expected.origin) != expected) {
        throw std::logic_error("replay diverged at event " + std::to_string(count(expected.position)));
    }
}
} // namespace kernelx
