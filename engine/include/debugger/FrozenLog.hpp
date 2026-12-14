#pragma once
#include <algorithm>
#include <memory>
#include <vector>

namespace kernelx {
// Completed blocks can be shared between checkpoints. No block points into a live vector.
template<class T>
class FrozenLog {
public:
    [[nodiscard]] std::size_t size() const noexcept { return count_; }
    [[nodiscard]] const T& at(std::size_t index) const {
        return blocks_.at(index / width)->at(index % width);
    }
    [[nodiscard]] std::vector<T> values() const {
        std::vector<T> result;
        result.reserve(count_);
        for (const auto& block : blocks_) result.insert(result.end(), block->begin(), block->end());
        return result;
    }
    [[nodiscard]] std::size_t new_bytes() const noexcept {
        return blocks_.size() * sizeof(Block) + copied_ * sizeof(T);
    }
    bool operator==(const FrozenLog& other) const {
        if (count_ != other.count_) return false;
        for (std::size_t i = 0; i < blocks_.size(); ++i) {
            if (blocks_[i] != other.blocks_[i] && *blocks_[i] != *other.blocks_[i]) return false;
        }
        return true;
    }

private:
    friend class StateCodec;
    using Block = std::shared_ptr<const std::vector<T>>;
    static constexpr std::size_t width = 128;
    std::vector<Block> blocks_;
    std::size_t count_ = 0;
    std::size_t copied_ = 0;

    // Only the checkpoint manager may supply a trusted earlier prefix on this branch.
    void freeze(const std::vector<T>& source, const FrozenLog* previous = nullptr) {
        count_ = source.size();
        const auto shared = previous ? std::min(previous->size(), count_) / width : 0;
        if (shared) blocks_.assign(previous->blocks_.begin(), previous->blocks_.begin() + shared);
        copied_ = count_ - shared * width;
        for (std::size_t i = shared * width; i < count_;) {
            const auto end = i + std::min(width, count_ - i);
            blocks_.push_back(std::make_shared<const std::vector<T>>(source.begin() + i, source.begin() + end));
            i = end;
        }
    }
};
} // namespace kernelx
