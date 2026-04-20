#pragma once

#include "process.h"

#include <chrono>
#include <istream>
#include <string>
#include <unordered_map>
#include <vector>

namespace processmanager {

class ProcReader {
public:
    ProcReader();

    std::vector<Process> snapshot();

    int  num_cpus()   const { return num_cpus_; }
    long hz()         const { return hz_; }
    long page_size()  const { return page_size_; }

    static bool parse_stat_stream(std::istream& in, Process& proc);
    static bool parse_status_stream(std::istream& in, Process& proc);
    static bool parse_cmdline_stream(std::istream& in, Process& proc);
    static std::string format_runtime(unsigned long long starttime_jiffies,
                                      unsigned long long uptime_jiffies,
                                      long hz);

private:
    bool parse_stat(pid_t pid, Process& proc);
    bool parse_status(pid_t pid, Process& proc);
    bool parse_cmdline(pid_t pid, Process& proc);

    struct PrevData {
        unsigned long long utime{0};
        unsigned long long stime{0};
        unsigned long long read_bytes{0};
        unsigned long long write_bytes{0};
        int new_ticks{0};
    };
    std::unordered_map<pid_t, PrevData> prev_;

    std::chrono::steady_clock::time_point last_tick_;
    bool first_snapshot_{true};

    int  num_cpus_{1};
    long page_size_{4096};
    long hz_{100};
    unsigned long long boot_time_sec_{0};

    void read_boot_time();
};

}  // namespace processmanager
