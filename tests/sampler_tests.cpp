#include "system_monitor/json.hpp"
#include "system_monitor/sampler.hpp"

#include <gtest/gtest.h>

using namespace monitor;

TEST(Sampler, CalculatesCpuUsageFromDeltas) {
    const std::vector<CpuTimes> previous{{"cpu", 100, 0, 100, 800, 0, 0, 0, 0}};
    const std::vector<CpuTimes> current{{"cpu", 150, 0, 150, 900, 0, 0, 0, 0}};

    const auto usage = Sampler::calculate_cpu_usage(previous, current);

    ASSERT_EQ(usage.size(), 1U);
    EXPECT_NEAR(usage[0].usage_percent, 50.0, 0.01);
}

TEST(Json, SerializesSnapshotShape) {
    Snapshot snapshot;
    snapshot.timestamp_ms = 10;
    snapshot.cpu_total = {"cpu", 12.5};
    snapshot.cpu_cores.push_back({"cpu0", 25.0});
    snapshot.memory.total_kb = 1024;
    snapshot.memory.available_kb = 512;
    snapshot.load = {1.0, 2.0, 3.0};
    snapshot.network.push_back({"eth0", 100, 200, 10.0, 20.0});
    snapshot.disks.push_back({"sda", 0, 0, 512.0, 1024.0});
    snapshot.processes.push_back({1, "root", "R", "init", 10, 5.0, 4096});

    const auto json = snapshot_to_json(snapshot);

    EXPECT_TRUE(json.find("\"timestamp\":10") != std::string::npos);
    EXPECT_TRUE(json.find("\"cpu\"") != std::string::npos);
    EXPECT_TRUE(json.find("\"processes\"") != std::string::npos);
    EXPECT_TRUE(json.find("\"command\":\"init\"") != std::string::npos);
}

int main(int argc, char** argv) {
    testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
