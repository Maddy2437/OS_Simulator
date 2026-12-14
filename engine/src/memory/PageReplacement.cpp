#include "memory/PageReplacement.hpp"
#include <algorithm>
#include <limits>
#include <stdexcept>

namespace kernelx {
namespace {
constexpr auto never = std::numeric_limits<std::uint64_t>::max();

class FifoReplacement final : public PageReplacementPolicy {
    std::uint64_t score(FrameOwner, Age age) const override { return never - age.loaded; }
};

class LruReplacement final : public PageReplacementPolicy {
    std::uint64_t score(FrameOwner, Age age) const override { return never - age.touched; }
};

class OptimalReplacement final : public PageReplacementPolicy {
public:
    void prepare(const ReferenceTrace& trace, std::uint64_t page_size) override {
        if (prepared_ || !page_size) throw std::logic_error("invalid Optimal preparation");
        validate_trace(trace);
        for (const auto& r : trace) {
            const auto vpn = VirtualPage{static_cast<std::uint64_t>(r.address) / page_size};
            uses_[{r.pid, vpn}].push_back(r.sequence);
        }
        trace_ = trace;
        prepared_ = true;
    }

    void save_trace(ReplacementState& state) const override {
        if (prepared_) state.future = trace_;
        state.cursor = cursor_;
    }

    void advance(const PageReference& r) override {
        if (!prepared_ || cursor_ == trace_.size() || trace_[cursor_] != r) {
            throw std::invalid_argument("Optimal requires the exact next predefined reference");
        }
        ++cursor_;
    }

    void finish() const override {
        if (!prepared_ || cursor_ != trace_.size()) throw std::logic_error("incomplete Optimal trace");
    }

    void reset() override {
        PageReplacementPolicy::reset();
        prepared_ = false;
        cursor_ = 0;
        trace_.clear();
        uses_.clear();
    }

private:
    std::uint64_t score(FrameOwner page, Age) const override {
        if (!prepared_ || !cursor_) throw std::logic_error("missing future trace");
        const auto found = uses_.find(page);
        if (found == uses_.end()) return never;
        const auto& positions = found->second;
        const auto next = std::ranges::upper_bound(positions, cursor_);
        return next == positions.end() ? never : *next;
    }

    bool prepared_ = false;
    std::size_t cursor_ = 0;
    ReferenceTrace trace_;
    std::map<FrameOwner, std::vector<std::uint64_t>> uses_;
};
} // namespace

void validate_trace(const ReferenceTrace& trace) {
    std::uint64_t expected = 1;
    for (const auto& r : trace) {
        if (r.sequence != expected++ || number(r.pid) <= 0 ||
            (r.access != AccessType::Read && r.access != AccessType::Write && r.access != AccessType::Execute)) {
            throw std::invalid_argument("trace needs consecutive sequences from 1, positive PIDs and valid accesses");
        }
    }
}

void PageReplacementPolicy::loaded(FrameOwner page) {
    const auto at = ++order_;
    if (!ages_.emplace(page, Age{at, at}).second) throw std::logic_error("duplicate residency");
}

void PageReplacementPolicy::referenced(FrameOwner page) { ages_.at(page).touched = ++order_; }

void PageReplacementPolicy::removed(FrameOwner page) {
    if (ages_.erase(page) != 1) throw std::logic_error("missing residency");
}

void PageReplacementPolicy::reset() {
    order_ = 0;
    ages_.clear();
}

std::optional<Victim> PageReplacementPolicy::victim(const FrameAllocator& frames, ProcessId requester,
                                                     ReplacementScope scope) const {
    if (ages_.size() != frames.owners().size()) throw std::logic_error("resident count mismatch");
    std::optional<Victim> best;
    std::uint64_t highest = 0;
    // Ordered frame IDs and strict comparison retain the lowest PFN on ties.
    for (const auto& [frame, page] : frames.owners()) {
        if (scope == ReplacementScope::Local && page.pid != requester) continue;
        const auto value = score(page, ages_.at(page));
        if (!best || value > highest) {
            best = Victim{page, frame};
            highest = value;
        }
    }
    return best;
}

PageReplacementManager::PageReplacementManager(ReplacementAlgorithm algorithm) {
    using enum ReplacementAlgorithm;
    switch (algorithm) {
    case Manual:
    case FreeOnly: break;
    case Fifo: policy_ = std::make_unique<FifoReplacement>(); break;
    case Lru: policy_ = std::make_unique<LruReplacement>(); break;
    case Optimal: policy_ = std::make_unique<OptimalReplacement>(); break;
    }
}

ReplacementState PageReplacementManager::state() const {
    ReplacementState result;
    if (policy_) {
        result.ages = policy_->ages_;
        result.order = policy_->order_;
        policy_->save_trace(result);
    }
    return result;
}

void PageReplacementManager::restore(const ReplacementState& saved, std::uint64_t page_size) {
    if (!policy_) return;
    policy_->reset();
    if (saved.future) {
        policy_->prepare(*saved.future, page_size);
        for (std::size_t i = 0; i < saved.cursor; ++i) policy_->advance(saved.future->at(i));
    }
    policy_->ages_ = saved.ages;
    policy_->order_ = saved.order;
}

void PageReplacementManager::loaded(FrameOwner page) { if (policy_) policy_->loaded(page); }
void PageReplacementManager::referenced(FrameOwner page) { if (policy_) policy_->referenced(page); }
void PageReplacementManager::removed(FrameOwner page) { if (policy_) policy_->removed(page); }
void PageReplacementManager::reset() { if (policy_) policy_->reset(); }
void PageReplacementManager::prepare(const ReferenceTrace& trace, std::uint64_t page_size) {
    if (policy_) policy_->prepare(trace, page_size);
}
void PageReplacementManager::advance(const PageReference& r) { if (policy_) policy_->advance(r); }
void PageReplacementManager::finish() const { if (policy_) policy_->finish(); }
std::optional<Victim> PageReplacementManager::victim(const FrameAllocator& frames, ProcessId requester,
                                                     ReplacementScope scope) const {
    if (!policy_) return {};
    return policy_->victim(frames, requester, scope);
}
} // namespace kernelx
