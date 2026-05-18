#pragma once

#include "models.hpp"

#include <chrono>
#include <filesystem>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace monitor {

class Sampler {
public:
    explicit Sampler(std::filesystem::path proc_root = "/proc");

    Snapshot sample();

    [[nodiscard]] static std::vector<CpuUsage> calculate_cpu_usage(
        const std::vector<CpuTimes>& previous,
        const std::vector<CpuTimes>& current);

private:
    std::vector<ProcessInfo> read_processes(std::uint64_t total_delta_ticks);

    std::filesystem::path proc_root_;
    std::vector<CpuTimes> previous_cpu_;
    std::unordered_map<std::string, NetworkDevice> previous_network_;
    std::unordered_map<std::string, DiskDevice> previous_disks_;
    std::unordered_map<int, std::uint64_t> previous_process_ticks_;
    std::chrono::steady_clock::time_point previous_time_;
    std::mutex mutex_;
};

} // namespace monitor
