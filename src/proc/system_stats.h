#pragma once

#include <cstdint>
#include <vector>

namespace processmanager {

struct CpuSample {
    int      core_id{-1};   // -1 = aggregate "cpu" line
    double   percent{0.0};  // 0–100

    // raw jiffies for delta calc
    uint64_t user{0}, nice{0}, system{0}, idle{0};
    uint64_t iowait{0}, irq{0}, softirq{0}, steal{0};

    uint64_t total()  const { return user+nice+system+idle+iowait+irq+softirq+steal; }
    uint64_t active() const { return user+nice+system+irq+softirq+steal; }
};

struct MemSample {
    uint64_t total_kb{0};
    uint64_t available_kb{0};
    uint64_t used_kb{0};
    double   used_percent{0.0};

    uint64_t swap_total_kb{0};
    uint64_t swap_free_kb{0};
    uint64_t swap_used_kb{0};
    double   swap_percent{0.0};
};

struct SystemSnapshot {
    // cpus[0] = aggregate, cpus[1..n] = per-core
    std::vector<CpuSample> cpus;
    MemSample mem;

    double   load_1{0.0};
    double   load_5{0.0};
    double   load_15{0.0};
    uint64_t uptime_sec{0};

    int total_procs{0};
    int running_procs{0};
    int sleeping_procs{0};
};

class SystemStatsReader {
public:
    SystemStatsReader();

    // read cpu/mem/load snapshot
    SystemSnapshot read();

    int num_cpus() const { return num_cpus_; }

private:
    void read_cpu(SystemSnapshot& snap);
    void read_mem(SystemSnapshot& snap);
    void read_loadavg(SystemSnapshot& snap);
    void read_uptime(SystemSnapshot& snap);

    std::vector<CpuSample> prev_cpus_;
    int  num_cpus_{0};
    bool first_read_{true};
};

}  // namespace processmanager
