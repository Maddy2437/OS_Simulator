#include "memory/MemoryManager.hpp"
#include <stdexcept>

namespace kernelx {
// Only a validated, permitted, nonresident reservation enters here.
// Use the same map/unmap path as explicit commands, including TLB invalidation.
FaultResolution MemoryManager::handle_fault(ReferenceRecord& record) {
    const auto& result = record.result;
    const FrameOwner incoming{result.pid, result.vpn};
    auto& frames = ram_.frames_;
    std::optional<FrameId> reuse;
    if (frames.owners().size() == frames.count()) {
        const auto victim = replacement_.victim(frames, incoming.pid, config_.scope);
        if (!victim) {
            ++stats_.exhaustions;
            return config_.replacement == ReplacementAlgorithm::FreeOnly
                ? FaultResolution::Exhausted : FaultResolution::NoEligibleVictim;
        }
        const auto [pid, vpn] = victim->page;
        const auto& old = space(pid).table().at(vpn);
        if (old.frame != victim->frame) throw std::logic_error("victim ownership mismatch");
        const ReplacementInfo change{*victim, incoming, config_.replacement, old.dirty};
        record.replacement = change;
        if (old.dirty) publish(pid, MemoryKind::DirtyPageWriteBack, change);
        unmap_page(pid, vpn);
        publish(pid, MemoryKind::PageEvicted, change);
        publish(incoming.pid, MemoryKind::PageReplacement, change);
        reuse = victim->frame;
    }
    const auto mapped = map_page(incoming.pid, incoming.vpn, reuse);
    if (!mapped.frame || (reuse && mapped.frame != reuse)) throw std::logic_error("frame reuse failed");
    return reuse ? FaultResolution::Replaced : FaultResolution::Loaded;
}
} // namespace kernelx
