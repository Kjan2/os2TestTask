#include "system_monitor/proc_reader.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <pwd.h>
#include <sstream>
#include <stdexcept>
#include <unistd.h>

namespace monitor {
namespace {

std::string trim(std::string value) {
    auto is_space = [](unsigned char ch) { return std::isspace(ch) != 0; };
    value.erase(value.begin(), std::find_if(value.begin(), value.end(), [&](char ch) { return !is_space(ch); }));
    value.erase(std::find_if(value.rbegin(), value.rend(), [&](char ch) { return !is_space(ch); }).base(), value.end());
    return value;
}

std::uint64_t parse_uint64(const std::string& value) {
    return static_cast<std::uint64_t>(std::stoull(value));
}

} // namespace

std::vector<CpuTimes> parse_cpu_times(const std::string& text) {
    std::vector<CpuTimes> cpus;
    std::istringstream input(text);
    std::string line;
    while (std::getline(input, line)) {
        if (!line.starts_with("cpu")) {
            continue;
        }

        std::istringstream row(line);
        CpuTimes cpu;
        row >> cpu.name >> cpu.user >> cpu.nice >> cpu.system >> cpu.idle >> cpu.iowait >> cpu.irq >> cpu.softirq >> cpu.steal;
        if (!cpu.name.empty()) {
            cpus.push_back(cpu);
        }
    }
    return cpus;
}

MemoryInfo parse_memory_info(const std::string& text) {
    MemoryInfo info;
    std::istringstream input(text);
    std::string key;
    std::uint64_t value = 0;
    std::string unit;

    while (input >> key >> value >> unit) {
        if (key == "MemTotal:") {
            info.total_kb = value;
        } else if (key == "MemFree:") {
            info.free_kb = value;
        } else if (key == "MemAvailable:") {
            info.available_kb = value;
        } else if (key == "Buffers:") {
            info.buffers_kb = value;
        } else if (key == "Cached:") {
            info.cached_kb = value;
        } else if (key == "SwapTotal:") {
            info.swap_total_kb = value;
        } else if (key == "SwapFree:") {
            info.swap_free_kb = value;
        }
    }
    return info;
}

LoadAverage parse_load_average(const std::string& text) {
    LoadAverage load;
    std::istringstream input(text);
    input >> load.one >> load.five >> load.fifteen;
    return load;
}

std::vector<NetworkDevice> parse_network_devices(const std::string& text) {
    std::vector<NetworkDevice> devices;
    std::istringstream input(text);
    std::string line;
    int line_number = 0;
    while (std::getline(input, line)) {
        ++line_number;
        if (line_number <= 2 || line.find(':') == std::string::npos) {
            continue;
        }

        const auto colon = line.find(':');
        NetworkDevice device;
        device.name = trim(line.substr(0, colon));

        std::istringstream fields(line.substr(colon + 1));
        std::uint64_t ignored = 0;
        fields >> device.rx_bytes;
        for (int i = 0; i < 7; ++i) {
            fields >> ignored;
        }
        fields >> device.tx_bytes;

        if (!device.name.empty()) {
            devices.push_back(device);
        }
    }
    return devices;
}

std::vector<DiskDevice> parse_disk_devices(const std::string& text) {
    std::vector<DiskDevice> devices;
    std::istringstream input(text);
    std::string line;
    while (std::getline(input, line)) {
        std::istringstream row(line);
        unsigned int major = 0;
        unsigned int minor = 0;
        DiskDevice device;
        std::uint64_t reads_completed = 0;
        std::uint64_t reads_merged = 0;
        std::uint64_t writes_completed = 0;
        std::uint64_t writes_merged = 0;
        row >> major >> minor >> device.name >> reads_completed >> reads_merged >> device.read_sectors;
        std::uint64_t ignored = 0;
        row >> ignored >> writes_completed >> writes_merged >> device.write_sectors;

        if (device.name.empty() || device.name.starts_with("loop") || device.name.starts_with("ram")) {
            continue;
        }
        devices.push_back(device);
    }
    return devices;
}

std::optional<ProcessInfo> parse_process_stat(int pid, const std::string& stat_text) {
    const auto open = stat_text.find('(');
    const auto close = stat_text.rfind(')');
    if (open == std::string::npos || close == std::string::npos || close <= open) {
        return std::nullopt;
    }

    ProcessInfo process;
    process.pid = pid;
    process.command = stat_text.substr(open + 1, close - open - 1);

    std::istringstream rest(stat_text.substr(close + 2));
    std::vector<std::string> fields;
    std::string field;
    while (rest >> field) {
        fields.push_back(field);
    }

    if (fields.size() < 22) {
        return std::nullopt;
    }

    process.state = fields[0];
    const auto utime = parse_uint64(fields[11]);
    const auto stime = parse_uint64(fields[12]);
    process.cpu_ticks = utime + stime;
    return process;
}

std::unordered_map<std::string, std::string> parse_status_fields(const std::string& text) {
    std::unordered_map<std::string, std::string> fields;
    std::istringstream input(text);
    std::string line;
    while (std::getline(input, line)) {
        const auto colon = line.find(':');
        if (colon == std::string::npos) {
            continue;
        }
        fields.emplace(line.substr(0, colon), trim(line.substr(colon + 1)));
    }
    return fields;
}

std::string read_text_file(const std::filesystem::path& path) {
    std::ifstream file(path);
    if (!file) {
        throw std::runtime_error("failed to open " + path.string());
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

std::string username_from_uid(unsigned int uid) {
    const passwd* pw = getpwuid(uid);
    if (pw != nullptr && pw->pw_name != nullptr) {
        return pw->pw_name;
    }
    return std::to_string(uid);
}

} // namespace monitor
