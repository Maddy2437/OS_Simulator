#pragma once

namespace kernelx {
enum class ProcessId : int {};
constexpr int number(ProcessId id) noexcept { return static_cast<int>(id); }
} // namespace kernelx
