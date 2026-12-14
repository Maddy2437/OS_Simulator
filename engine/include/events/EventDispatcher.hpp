#pragma once
#include "events/SimulationEvent.hpp"
#include <array>
#include <functional>
#include <memory>
#include <stdexcept>
#include <utility>

namespace kernelx {
// Exactly one callback per payload type. Registration changes affect future calls.
class EventDispatcher {
public:
    template<class T>
    void register_handler(std::function<void(const T&)> handler) {
        if (!handler) throw std::invalid_argument("empty event handler");
        auto& slot = handlers_[index<T>];
        if (slot) throw std::logic_error("handler already registered");
        slot = std::make_shared<Callback>(
            [fn = std::move(handler)](const SimulationEvent& event) {
                fn(std::get<T>(event.payload()));
            });
    }

    template<class T>
    bool unregister_handler() noexcept {
        return static_cast<bool>(std::exchange(handlers_[index<T>], nullptr));
    }

    // False means no handler. Exceptions from registered handlers propagate.
    [[nodiscard]] bool dispatch(const SimulationEvent& event) const;

private:
    using Callback = std::function<void(const SimulationEvent&)>;
    template<class T>
    static constexpr auto index = Payload{std::in_place_type<T>}.index();

    std::array<std::shared_ptr<const Callback>, std::variant_size_v<Payload>> handlers_{};
};
} // namespace kernelx
