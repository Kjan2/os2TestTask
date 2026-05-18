#include "system_monitor/json.hpp"

#include <iomanip>
#include <sstream>

namespace monitor {
namespace {

void append_number(std::ostringstream& output, double value) {
    output << std::fixed << std::setprecision(2) << value;
}

} // namespace

std::string escape_json_string(const std::string& value) {
    std::ostringstream output;
    for (const char ch : value) {
        switch (ch) {
            case '\\':
                output << "\\\\";
                break;
            case '"':
                output << "\\\"";
                break;
            case '\n':
                output << "\\n";
                break;
            case '\r':
                output << "\\r";
                break;
            case '\t':
                output << "\\t";
                break;
            default:
                if (static_cast<unsigned char>(ch) < 0x20) {
                    output << "\\u" << std::hex << std::setw(4) << std::setfill('0') << static_cast<int>(ch);
                } else {
                    output << ch;
                }
        }
    }
    return output.str();
}

std::string snapshot_to_json(const Snapshot& snapshot) {
    std::ostringstream json;
    json << "{";
    json << "\"timestamp\":" << snapshot.timestamp_ms << ",";

    json << "\"cpu\":{\"total\":";
    append_number(json, snapshot.cpu_total.usage_percent);
    json << ",\"cores\":[";
    for (std::size_t i = 0; i < snapshot.cpu_cores.size(); ++i) {
        if (i > 0) {
            json << ",";
        }
        json << "{\"name\":\"" << escape_json_string(snapshot.cpu_cores[i].name) << "\",\"usage\":";
        append_number(json, snapshot.cpu_cores[i].usage_percent);
        json << "}";
    }
    json << "]},";

    json << "\"memory\":{";
    json << "\"total\":" << snapshot.memory.total_kb * 1024 << ",";
    json << "\"used\":" << snapshot.memory.used_kb() * 1024 << ",";
    json << "\"free\":" << snapshot.memory.free_kb * 1024 << ",";
    json << "\"available\":" << snapshot.memory.available_kb * 1024 << ",";
    json << "\"swapTotal\":" << snapshot.memory.swap_total_kb * 1024 << ",";
    json << "\"swapFree\":" << snapshot.memory.swap_free_kb * 1024;
    json << "},";

    json << "\"load\":{";
    json << "\"one\":";
    append_number(json, snapshot.load.one);
    json << ",\"five\":";
    append_number(json, snapshot.load.five);
    json << ",\"fifteen\":";
    append_number(json, snapshot.load.fifteen);
    json << "},";

    json << "\"network\":[";
    for (std::size_t i = 0; i < snapshot.network.size(); ++i) {
        if (i > 0) {
            json << ",";
        }
        const auto& device = snapshot.network[i];
        json << "{\"name\":\"" << escape_json_string(device.name) << "\",";
        json << "\"rxBytes\":" << device.rx_bytes << ",\"txBytes\":" << device.tx_bytes << ",";
        json << "\"rxRate\":";
        append_number(json, device.rx_bytes_per_sec);
        json << ",\"txRate\":";
        append_number(json, device.tx_bytes_per_sec);
        json << "}";
    }
    json << "],";

    json << "\"disks\":[";
    for (std::size_t i = 0; i < snapshot.disks.size(); ++i) {
        if (i > 0) {
            json << ",";
        }
        const auto& disk = snapshot.disks[i];
        json << "{\"name\":\"" << escape_json_string(disk.name) << "\",";
        json << "\"readRate\":";
        append_number(json, disk.read_bytes_per_sec);
        json << ",\"writeRate\":";
        append_number(json, disk.write_bytes_per_sec);
        json << "}";
    }
    json << "],";

    json << "\"processes\":[";
    for (std::size_t i = 0; i < snapshot.processes.size(); ++i) {
        if (i > 0) {
            json << ",";
        }
        const auto& process = snapshot.processes[i];
        json << "{\"pid\":" << process.pid << ",";
        json << "\"user\":\"" << escape_json_string(process.user) << "\",";
        json << "\"state\":\"" << escape_json_string(process.state) << "\",";
        json << "\"command\":\"" << escape_json_string(process.command) << "\",";
        json << "\"cpuPercent\":";
        append_number(json, process.cpu_percent);
        json << ",\"memoryBytes\":" << process.memory_bytes << "}";
    }
    json << "]";

    json << "}";
    return json.str();
}

} // namespace monitor
