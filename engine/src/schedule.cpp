#include "scheduler/Simulation.hpp"
#include <charconv>
#include <iomanip>
#include <iostream>
#include <stdexcept>

namespace {
using namespace kernelx;
constexpr std::string_view usage = R"(kernelx_schedule [--scenario A..F | --process arrival,burst,priority[,io_after,io_duration] ...]
                 [--algorithm fcfs|sjf|srtf|rr|priority|priority-preemptive | --compare]
                 [--quantum ticks] [--switch ticks]
Defaults to scenario A, FCFS, quantum 2 and switch cost 0. Lower priority numbers win.
Repeat --process to assign PIDs in input order. Scenario F includes I/O.
)";

template<class T>
T integer(std::string_view text) {
    T value{};
    const auto end = text.data() + text.size();
    const auto [ptr, error] = std::from_chars(text.data(), end, value);
    if (error != std::errc{} || ptr != end) throw std::invalid_argument("expected an integer");
    return value;
}

Job parse_job(std::string_view value) {
    std::vector<std::string_view> fields;
    while (true) {
        auto comma = value.find(',');
        fields.push_back(value.substr(0, comma));
        if (comma == value.npos) break;
        value.remove_prefix(comma + 1);
    }
    if (fields.size() != 3 && fields.size() != 5) throw std::invalid_argument("expected 3 or 5 fields");
    Job job{integer<Tick>(fields[0]), integer<Tick>(fields[1]), integer<int>(fields[2])};
    if (fields.size() == 5) job.io = IoPlan{integer<Tick>(fields[3]), integer<Tick>(fields[4])};
    return job;
}

SchedulingAlgorithm parse_algorithm(std::string_view value) {
    for (auto algorithm : algorithms) {
        if (value == to_string(algorithm)) return algorithm;
    }
    throw std::invalid_argument("unknown algorithm");
}

void summary(const std::vector<SchedulingResult>& results) {
    std::cout << std::defaultfloat << std::setprecision(6)
              << "Algorithm               Avg WT     Avg TAT      Avg RT      CPU %    Jobs/tick    Switches     Elapsed\n";
    for (const auto& result : results) {
        const auto& m = result.metrics;
        std::cout << std::left << std::setw(19) << to_string(result.algorithm) << std::right
                  << ' ' << std::setw(10) << m.average_waiting << ' ' << std::setw(11) << m.average_turnaround
                  << ' ' << std::setw(11) << m.average_response << ' ' << std::setw(10) << m.utilization
                  << ' ' << std::setw(12) << m.throughput << ' ' << std::setw(11) << m.switches
                  << ' ' << std::setw(11) << m.elapsed << '\n';
    }
}

void detail(const SchedulingResult& result) {
    std::cout << "\nCPU timeline [start,end)\n";
    for (const auto& s : result.chart.segments) {
        std::cout << '[' << s.start << ',' << s.end << ") ";
        if (s.pid) std::cout << "P" << number(*s.pid);
        else if (s.type == SegmentType::Idle) std::cout << "Idle";
        else std::cout << "Switch from P" << number(s.from.value()) << " (reserved P"
                       << number(s.reserved.value()) << ')';
        std::cout << '\n';
    }
    const auto& m = result.metrics;
    std::cout << "CPU " << m.cpu << "   Idle " << m.idle << "   Switching " << m.switching
              << "\n\nPID   Arrival   CPU   Blocked   Finish   TAT    WT    RT\n";
    for (const auto& p : m.processes) {
        std::cout << 'P' << std::left << std::setw(4) << number(p.pid) << std::right
                  << ' ' << std::setw(7) << p.arrival << ' ' << std::setw(5) << p.cpu << ' ' << std::setw(9) << p.blocked
                  << ' ' << std::setw(8) << p.completion.value() << ' ' << std::setw(5) << p.turnaround.value()
                  << ' ' << std::setw(5) << p.waiting << ' ' << std::setw(5) << p.response.value() << '\n';
    }
    std::cout << "\nScheduling decisions\n";
    for (const auto& d : result.decisions) std::cout << "t=" << d.at << "  " << explain(d) << '\n';
}
} // namespace

int main(int argc, char** argv) try {
    using namespace kernelx;
    ScheduleConfig config;
    Workload jobs;
    std::optional<char> preset;
    std::optional<SchedulingAlgorithm> algorithm;
    bool all = false;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "--help") {
            std::cout << usage;
            return 0;
        }
        if (arg == "--compare") {
            all = true;
            continue;
        }
        if (++i == argc) throw std::invalid_argument("missing option value");
        const std::string_view value = argv[i];
        if (arg == "--algorithm") algorithm = parse_algorithm(value);
        else if (arg == "--scenario" && value.size() == 1) preset = value.front();
        else if (arg == "--process") jobs.push_back(parse_job(value));
        else if (arg == "--quantum") config.quantum = integer<Tick>(value);
        else if (arg == "--switch") config.switch_cost = integer<Tick>(value);
        else throw std::invalid_argument("invalid option or value");
    }
    if (preset && !jobs.empty()) throw std::invalid_argument("choose a scenario or custom jobs");
    if (all && algorithm) throw std::invalid_argument("choose one algorithm or comparison");
    if (jobs.empty()) jobs = scenario(preset.value_or('A'));

    std::vector<SchedulingResult> results;
    if (all) results = compare(jobs, config);
    else results.push_back(simulate(jobs, algorithm.value_or(SchedulingAlgorithm::Fcfs), config));
    std::cout << "KERNELX  |  " << jobs.size() << " processes  |  quantum " << config.quantum
              << "  |  switch cost " << config.switch_cost << "\n";
    for (std::size_t i = 0; i < jobs.size(); ++i) {
        const auto& job = jobs[i];
        std::cout << 'P' << i + 1 << "  arrival " << job.arrival << "  burst " << job.burst
                  << "  priority " << job.priority;
        if (job.io) std::cout << "  I/O after " << job.io->after_cpu << " for " << job.io->duration;
        std::cout << '\n';
    }
    std::cout << '\n';
    summary(results);
    if (!all) detail(results.front());
} catch (const std::exception& error) {
    std::cerr << "Error: " << error.what() << '\n' << usage;
    return 1;
}
