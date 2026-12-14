#pragma once
#include <algorithm>
#include <memory>
#include <stdexcept>
#include <vector>

namespace kernelx {
// Immutable blocks and their completed directories are shared between checkpoints.
// Short tails stay independent. Indexing never walks a chain of earlier snapshots.
template<class T>
class FrozenLog {
public:
    [[nodiscard]] std::size_t size() const noexcept { return count_; }
    [[nodiscard]] const T& at(std::size_t index) const {
        if (index >= count_) throw std::out_of_range("frozen history index");
        return (*block(index / width))[index % width];
    }
    [[nodiscard]] std::vector<T> values(std::size_t extra = 0) const {
        std::vector<T> result;
        result.reserve(count_ + extra);
        for (std::size_t i = 0; i < blocks(); ++i) {
            const auto& part = *block(i);
            result.insert(result.end(), part.begin(), part.end());
        }
        return result;
    }
    [[nodiscard]] std::size_t new_bytes() const noexcept {
        return groups_.size() * sizeof(Group) + (tail_.size() + grouped_) * sizeof(Block) + copied_ * sizeof(T);
    }
    bool operator==(const FrozenLog& other) const {
        if (count_ != other.count_) return false;
        for (std::size_t i = 0; i < blocks(); ++i) {
            if (block(i) != other.block(i) && *block(i) != *other.block(i)) return false;
        }
        return true;
    }

private:
    friend class StateCodec;
    using Block = std::shared_ptr<const std::vector<T>>;
    using Group = std::shared_ptr<const std::vector<Block>>;
    static constexpr std::size_t width = 32;
    std::vector<Group> groups_;
    std::vector<Block> tail_;
    std::size_t count_ = 0;
    std::size_t copied_ = 0;
    std::size_t grouped_ = 0;

    [[nodiscard]] std::size_t blocks() const { return groups_.size() * width + tail_.size(); }
    [[nodiscard]] const Block& block(std::size_t i) const {
        const auto group = i / width;
        return group < groups_.size() ? (*groups_[group])[i % width] : tail_[i % width];
    }

    // Only the checkpoint manager supplies an earlier prefix of this append-only branch.
    void freeze(const std::vector<T>& source, const FrozenLog* previous = nullptr) {
        count_ = source.size();
        if (previous) {
            if (previous->count_ > count_) throw std::logic_error("history prefix exceeds live history");
            groups_ = previous->groups_;
            tail_ = previous->tail_;
            if (previous->count_ == count_) return;
            if (previous->count_ % width) tail_.pop_back();
        }
        for (std::size_t i = blocks() * width; i < count_;) {
            const auto length = std::min(width, count_ - i);
            tail_.push_back(std::make_shared<const std::vector<T>>(source.begin() + i, source.begin() + i + length));
            if (length == width && tail_.size() == width) {
                groups_.push_back(std::make_shared<const std::vector<Block>>(std::move(tail_)));
                tail_.clear();
                grouped_ += width;
            }
            copied_ += length;
            i += length;
        }
    }
};
} // namespace kernelx
