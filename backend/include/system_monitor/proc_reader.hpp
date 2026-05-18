#pragma once

#include "models.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace monitor {

std::vector<CpuTimes> parse_cpu_times(const std::string& text);
MemoryInfo parse_memory_info(const std::string& text);
LoadAverage parse_load_average(const std::string& text);
std::vector<NetworkDevice> parse_network_devices(const std::string& text);
std::vector<DiskDevice> parse_disk_devices(const std::string& text);
std::optional<ProcessInfo> parse_process_stat(int pid, const std::string& stat_text);
std::unordered_map<std::string, std::string> parse_status_fields(const std::string& text);

std::string read_text_file(const std::filesystem::path& path);
std::string username_from_uid(unsigned int uid);

} // namespace monitor
