#include "../include/system_monitor/sampler.hpp"

#include "../include/system_monitor/proc_reader.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <sys/types.h>
#include <unistd.h>

namespace monitor {
namespace {

std::uint64_t now_ms() {
    const auto now = std::chrono::system_clock::now().time_since_epoch();
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(now).count());
}

std::unordered_map<std::string, NetworkDevice> index_network(const std::vector<NetworkDevice>& devices) {
    std::unordered_map<std::string, NetworkDevice> result;
    for (const auto& device : devices) {
        result.emplace(device.name, device);
    }
    return result;
}

std::unordered_map<std::string, DiskDevice> index_disks(const std::vector<DiskDevice>& devices) {
    std::unordered_map<std::string, DiskDevice> result;
    for (const auto& device : devices) {
        result.emplace(device.name, device);
    }
    return result;
}

unsigned int uid_from_status(const std::unordered_map<std::string, std::string>& status) {
    const auto uid_it = status.find("Uid");
    if (uid_it == status.end()) {
        return 0;
    }
    std::istringstream input(uid_it->second);
    unsigned int uid = 0;
    input >> uid;
    return uid;
}

std::uint64_t rss_bytes_from_status(const std::unordered_map<std::string, std::string>& status) {
    const auto rss_it = status.find("VmRSS");
    if (rss_it == status.end()) {
        return 0;
    }
    std::istringstream input(rss_it->second);
    std::uint64_t kb = 0;
    input >> kb;
    return kb * 1024;
}

std::string first_non_empty_command(const std::string& cmdline, const std::string& fallback) {
    if (cmdline.empty()) {
        return fallback;
    }
    std::string command = cmdline;
    std::replace(command.begin(), command.end(), '\0', ' ');
    while (!command.empty() && command.back() == ' ') {
        command.pop_back();
    }
    return command.empty() ? fallback : command;
}

} // namespace

Sampler::Sampler(std::filesystem::path proc_root)
    : proc_root_(std::move(proc_root)),
      previous_time_(std::chrono::steady_clock::now()) {}

std::vector<CpuUsage> Sampler::calculate_cpu_usage(const std::vector<CpuTimes>& previous, const std::vector<CpuTimes>& current) {
    std::vector<CpuUsage> usage;
    usage.reserve(current.size());
    for (std::size_t i = 0; i < current.size(); ++i) {
        CpuUsage item;
        item.name = current[i].name;
        if (i < previous.size() && previous[i].name == current[i].name) {
            const auto total_delta = current[i].total_ticks() - previous[i].total_ticks();
            const auto idle_delta = current[i].idle_ticks() - previous[i].idle_ticks();
            if (total_delta > 0 && total_delta >= idle_delta) {
                item.usage_percent = 100.0 * static_cast<double>(total_delta - idle_delta) / static_cast<double>(total_delta);
            }
        }
        usage.push_back(item);
    }
    return usage;
}

Snapshot Sampler::sample() {
    std::lock_guard lock(mutex_);

    Snapshot snapshot;
    snapshot.timestamp_ms = now_ms();

    const auto now = std::chrono::steady_clock::now();
    const double elapsed_seconds = std::max(
        0.001,
        std::chrono::duration<double>(now - previous_time_).count());

    const auto cpus = parse_cpu_times(read_text_file(proc_root_ / "stat"));
    const auto cpu_usage = calculate_cpu_usage(previous_cpu_, cpus);
    if (!cpu_usage.empty()) {
        snapshot.cpu_total = cpu_usage.front();
        snapshot.cpu_cores.assign(cpu_usage.begin() + 1, cpu_usage.end());
    }

    std::uint64_t total_delta_ticks = 0;
    if (!previous_cpu_.empty() && !cpus.empty()) {
        total_delta_ticks = cpus.front().total_ticks() - previous_cpu_.front().total_ticks();
    }

    snapshot.memory = parse_memory_info(read_text_file(proc_root_ / "meminfo"));
    snapshot.load = parse_load_average(read_text_file(proc_root_ / "loadavg"));

    snapshot.network = parse_network_devices(read_text_file(proc_root_ / "net" / "dev"));
    for (auto& device : snapshot.network) {
        const auto previous = previous_network_.find(device.name);
        if (previous != previous_network_.end()) {
            device.rx_bytes_per_sec = static_cast<double>(device.rx_bytes - previous->second.rx_bytes) / elapsed_seconds;
            device.tx_bytes_per_sec = static_cast<double>(device.tx_bytes - previous->second.tx_bytes) / elapsed_seconds;
        }
    }

    snapshot.disks = parse_disk_devices(read_text_file(proc_root_ / "diskstats"));
    for (auto& disk : snapshot.disks) {
        const auto previous = previous_disks_.find(disk.name);
        if (previous != previous_disks_.end()) {
            disk.read_bytes_per_sec = static_cast<double>(disk.read_sectors - previous->second.read_sectors) * 512.0 / elapsed_seconds;
            disk.write_bytes_per_sec = static_cast<double>(disk.write_sectors - previous->second.write_sectors) * 512.0 / elapsed_seconds;
        }
    }

    snapshot.processes = read_processes(total_delta_ticks);

    previous_cpu_ = cpus;
    previous_network_ = index_network(snapshot.network);
    previous_disks_ = index_disks(snapshot.disks);
    previous_time_ = now;

    return snapshot;
}

std::vector<ProcessInfo> Sampler::read_processes(std::uint64_t total_delta_ticks) {
    std::vector<ProcessInfo> processes;

    for (const auto& entry : std::filesystem::directory_iterator(proc_root_)) {
        if (!entry.is_directory()) {
            continue;
        }
        const auto filename = entry.path().filename().string();
        if (filename.empty() || !std::all_of(filename.begin(), filename.end(), ::isdigit)) {
            continue;
        }

        const int pid = std::stoi(filename);
        try {
            auto parsed = parse_process_stat(pid, read_text_file(entry.path() / "stat"));
            if (!parsed.has_value()) {
                continue;
            }

            const auto status = parse_status_fields(read_text_file(entry.path() / "status"));
            parsed->user = username_from_uid(uid_from_status(status));
            parsed->memory_bytes = rss_bytes_from_status(status);

            try {
                parsed->command = first_non_empty_command(read_text_file(entry.path() / "cmdline"), parsed->command);
            } catch (const std::exception&) {
            }

            const auto previous = previous_process_ticks_.find(pid);
            if (previous != previous_process_ticks_.end() && total_delta_ticks > 0) {
                const auto proc_delta = parsed->cpu_ticks - previous->second;
                parsed->cpu_percent = 100.0 * static_cast<double>(proc_delta) / static_cast<double>(total_delta_ticks);
            }

            processes.push_back(*parsed);
        } catch (const std::exception&) {
            continue;
        }
    }

    previous_process_ticks_.clear();
    for (const auto& process : processes) {
        previous_process_ticks_[process.pid] = process.cpu_ticks;
    }

    std::sort(processes.begin(), processes.end(), [](const ProcessInfo& lhs, const ProcessInfo& rhs) {
        if (std::fabs(lhs.cpu_percent - rhs.cpu_percent) > 0.001) {
            return lhs.cpu_percent > rhs.cpu_percent;
        }
        return lhs.memory_bytes > rhs.memory_bytes;
    });
    if (processes.size() > 80) {
        processes.resize(80);
    }

    return processes;
}

} // namespace monitor
