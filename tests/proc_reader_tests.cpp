#include "system_monitor/json.hpp"
#include "system_monitor/proc_reader.hpp"

#include <gtest/gtest.h>

using namespace monitor;

TEST(ProcReader, ParsesCpuTimes) {
    const auto cpus = parse_cpu_times(
        "cpu  100 0 50 850 0 0 0 0 0 0\n"
        "cpu0 40 0 20 440 0 0 0 0 0 0\n"
        "cpu1 60 0 30 410 0 0 0 0 0 0\n");

    ASSERT_EQ(cpus.size(), 3U);
    EXPECT_EQ(cpus[0].name, "cpu");
    EXPECT_EQ(cpus[0].total_ticks(), 1000U);
    EXPECT_EQ(cpus[1].idle_ticks(), 440U);
}

TEST(ProcReader, ParsesMemoryInfo) {
    const auto memory = parse_memory_info(
        "MemTotal:       1000000 kB\n"
        "MemFree:         100000 kB\n"
        "MemAvailable:    600000 kB\n"
        "Buffers:          50000 kB\n"
        "Cached:          200000 kB\n"
        "SwapTotal:       300000 kB\n"
        "SwapFree:        250000 kB\n");

    EXPECT_EQ(memory.total_kb, 1000000U);
    EXPECT_EQ(memory.used_kb(), 400000U);
    EXPECT_EQ(memory.swap_free_kb, 250000U);
}

TEST(ProcReader, ParsesNetworkDevices) {
    const auto devices = parse_network_devices(
        "Inter-| Receive | Transmit\n"
        " face |bytes packets errs drop fifo frame compressed multicast|bytes packets errs drop fifo colls carrier compressed\n"
        "  eth0: 1000 1 0 0 0 0 0 0 2000 2 0 0 0 0 0 0\n");

    ASSERT_EQ(devices.size(), 1U);
    EXPECT_EQ(devices[0].name, "eth0");
    EXPECT_EQ(devices[0].rx_bytes, 1000U);
    EXPECT_EQ(devices[0].tx_bytes, 2000U);
}

TEST(ProcReader, ParsesDiskDevices) {
    const auto disks = parse_disk_devices("   8       0 sda 10 0 100 0 20 0 200 0 0 0 0 0 0 0 0 0 0\n");

    ASSERT_EQ(disks.size(), 1U);
    EXPECT_EQ(disks[0].name, "sda");
    EXPECT_EQ(disks[0].read_sectors, 100U);
    EXPECT_EQ(disks[0].write_sectors, 200U);
}

TEST(ProcReader, ParsesProcessStatWithSpacesInCommand) {
    const auto process = parse_process_stat(42, "42 (worker thread) S 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21 22\n");

    ASSERT_TRUE(process.has_value());
    EXPECT_EQ(process->pid, 42);
    EXPECT_EQ(process->command, "worker thread");
    EXPECT_EQ(process->state, "S");
    EXPECT_EQ(process->cpu_ticks, 23U);
}

TEST(Json, EscapesStrings) {
    EXPECT_EQ(escape_json_string("a\"b\\c\n"), "a\\\"b\\\\c\\n");
}
