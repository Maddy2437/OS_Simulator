#pragma once
#include "memory/PhysicalMemory.hpp"
#include <memory>
#include <vector>

namespace kernelx {
struct PageReference {
    std::uint64_t sequence;
    ProcessId pid;
    VirtualAddress address;
    AccessType access = AccessType::Read;
    bool operator==(const PageReference&) const = default;
};
using ReferenceTrace = std::vector<PageReference>;
void validate_trace(const ReferenceTrace& trace);

struct Victim {
    FrameOwner page;
    FrameId frame;
    bool operator==(const Victim&) const = default;
};

struct ResidencyAge {
    std::uint64_t loaded, touched;
    bool operator==(const ResidencyAge&) const = default;
};

struct ReplacementState {
    std::map<FrameOwner, ResidencyAge> ages;
    std::uint64_t order = 0;
    std::optional<ReferenceTrace> future;
    std::size_t cursor = 0;
    bool operator==(const ReplacementState&) const = default;
};

// Only policy metadata is stored here. The allocator supplies the live candidates.
class PageReplacementPolicy {
public:
    virtual ~PageReplacementPolicy() = default;
    void loaded(FrameOwner page);
    void referenced(FrameOwner page);
    void removed(FrameOwner page);
    virtual void reset();
    [[nodiscard]] std::optional<Victim> victim(const FrameAllocator& frames, ProcessId requester,
                                              ReplacementScope scope) const;
    virtual void prepare(const ReferenceTrace&, std::uint64_t) {}
    virtual void advance(const PageReference&) {}
    virtual void finish() const {}

protected:
    friend class PageReplacementManager;
    using Age = ResidencyAge;
    virtual void save_trace(ReplacementState&) const {}
    [[nodiscard]] virtual std::uint64_t score(FrameOwner page, Age age) const = 0;

private:
    std::map<FrameOwner, Age> ages_;
    std::uint64_t order_ = 0;
};

class PageReplacementManager {
public:
    explicit PageReplacementManager(ReplacementAlgorithm algorithm);
    void loaded(FrameOwner page);
    void referenced(FrameOwner page);
    void removed(FrameOwner page);
    void reset();
    void prepare(const ReferenceTrace& trace, std::uint64_t page_size);
    void advance(const PageReference& reference);
    void finish() const;
    [[nodiscard]] ReplacementState state() const;
    [[nodiscard]] std::optional<Victim> victim(const FrameAllocator& frames, ProcessId requester,
                                              ReplacementScope scope) const;
private:
    friend class StateCodec;
    void restore(const ReplacementState& state, std::uint64_t page_size);
    std::unique_ptr<PageReplacementPolicy> policy_;
};
} // namespace kernelx
