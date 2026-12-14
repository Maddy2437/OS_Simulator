#pragma once
#include "debugger/DebuggerController.hpp"
#include "scheduler/Simulation.hpp"
#include <emscripten/val.h>
#include <stdexcept>

namespace kernelx::web {
using JS = emscripten::val;
inline JS js(const JS& v) { return v; }
inline JS js(bool v) { return JS(v); }
inline JS js(std::string_view v) { return JS(std::string(v)); }
inline JS js(double v) { return JS(v); }
inline JS js(const char* v) { return JS(std::string(v)); }

// Web workloads are bounded. Reject any accidental widening beyond JS safe integers.
template<class T> requires (std::is_integral_v<T> || std::is_enum_v<T>)
JS js(T v) {
    const auto n = static_cast<double>(v);
    if (n < -9007199254740991.0 || n > 9007199254740991.0) throw std::overflow_error("unsafe integer");
    return JS(n);
}
template<class T> JS js(const std::optional<T>& v) { return v ? js(*v) : JS::null(); }

inline JS object(std::initializer_list<std::pair<const char*, JS>> fields) {
    auto out = JS::object();
    for (const auto& [key, value] : fields) out.set(key, value);
    return out;
}
template<class Range, class F> JS list(const Range& rows, F make) {
    auto out = JS::array();
    unsigned i = 0;
    for (const auto& row : rows) out.set(i++, make(row));
    return out;
}

JS view(const DebuggerController& d, std::size_t offset);
JS reference(const ReferenceRecord& r);
JS metrics(const SchedulingMetrics& m);
JS diff(const DebuggerController& d, SnapshotId a, SnapshotId b);
} // namespace kernelx::web
