#pragma once

#include "system_monitor/models.hpp"

#include <string>

namespace monitor {

std::string escape_json_string(const std::string& value);
std::string snapshot_to_json(const Snapshot& snapshot);

} // namespace monitor
