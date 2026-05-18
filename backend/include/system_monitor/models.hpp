#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace monitor {

struct CpuTimes {
    std::string name;
    std::uint64_t user = 0;
    std::uint64_t nice = 0;
    std::uint64_t system = 0;
    std::uint64_t idle = 0;
    std::uint64_t iowait = 0;
    std::uint64_t irq = 0;
    std::uint64_t softirq = 0;
    std::uint64_t steal = 0;

    [[nodiscard]] std::uint64_t idle_ticks() const { return idle + iowait; }
    [[nodiscard]] std::uint64_t total_ticks() const {
        return user + nice + system + idle + iowait + irq + softirq + steal;
    }
};

struct CpuUsage {
    std::string name;
    double usage_percent = 0.0;
};

struct MemoryInfo {
    std::uint64_t total_kb = 0;
    std::uint64_t free_kb = 0;
    std::uint64_t available_kb = 0;
    std::uint64_t buffers_kb = 0;
    std::uint64_t cached_kb = 0;
    std::uint64_t swap_total_kb = 0;
    std::uint64_t swap_free_kb = 0;

    [[nodiscard]] std::uint64_t used_kb() const {
        if (available_kb > 0 && total_kb >= available_kb) {
            return total_kb - available_kb;
        }
        const auto reclaimable = free_kb + buffers_kb + cached_kb;
        return total_kb > reclaimable ? total_kb - reclaimable : 0;
    }
};

struct LoadAverage {
    double one = 0.0;
    double five = 0.0;
    double fifteen = 0.0;
};

struct NetworkDevice {
    std::string name;
    std::uint64_t rx_bytes = 0;
    std::uint64_t tx_bytes = 0;
    double rx_bytes_per_sec = 0.0;
    double tx_bytes_per_sec = 0.0;
};

struct DiskDevice {
    std::string name;
    std::uint64_t read_sectors = 0;
    std::uint64_t write_sectors = 0;
    double read_bytes_per_sec = 0.0;
    double write_bytes_per_sec = 0.0;
};

struct ProcessInfo {
    int pid = 0;
    std::string user;
    std::string state;
    std::string command;
    std::uint64_t cpu_ticks = 0;
    double cpu_percent = 0.0;
    std::uint64_t memory_bytes = 0;
};

struct Snapshot {
    std::uint64_t timestamp_ms = 0;
    CpuUsage cpu_total;
    std::vector<CpuUsage> cpu_cores;
    MemoryInfo memory;
    LoadAverage load;
    std::vector<NetworkDevice> network;
    std::vector<DiskDevice> disks;
    std::vector<ProcessInfo> processes;
};

} // namespace monitor
