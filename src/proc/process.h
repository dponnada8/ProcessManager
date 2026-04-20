#pragma once

#include <optional>
#include <string>
#include <vector>
#include <sys/types.h>

namespace processmanager {

enum class ProcessState { Running, Sleeping, DiskWait, Zombie, Stopped, Unknown };

inline char state_to_char(ProcessState s) {
    switch (s) {
        case ProcessState::Running:  return 'R';
        case ProcessState::Sleeping: return 'S';
        case ProcessState::DiskWait: return 'D';
        case ProcessState::Zombie:   return 'Z';
        case ProcessState::Stopped:  return 'T';
        default:                     return '?';
    }
}

struct Process {
    pid_t       pid{0};
    pid_t       ppid{0};
    std::string name;       // comm from /proc/pid/stat (≤15 chars)
    std::string cmdline;    // full argv joined by spaces; empty for kernel threads
    std::vector<std::string> argv;
    std::string username;   // resolved from real UID in /proc/pid/status

    ProcessState state{ProcessState::Unknown};

    unsigned long long utime{0};      // user-mode CPU jiffies
    unsigned long long stime{0};      // kernel-mode CPU jiffies
    unsigned long long starttime{0};  // jiffies since boot

    double cpu_percent{0.0};  // % of one logical CPU core (can exceed 100 on SMP)
    double mem_mb{0.0};
    long   rss_pages{0};      // field 24 of /proc/pid/stat

    long priority{0};
    long nice{0};
    int  num_threads{1};

    unsigned long long read_bytes{0};
    unsigned long long write_bytes{0};
    double read_bytes_per_sec{0.0};
    double write_bytes_per_sec{0.0};

    std::string runtime;       // e.g. "2d03h", "45m12s", "8s"
    bool        is_new{false}; // true for ~3 refresh ticks after first appearance
    int         new_ticks{0};

    std::optional<double> cpu_limit_percent;
    std::optional<double> mem_warn_mb;
    bool cpu_throttled{false};  // currently SIGSTOP'd by Throttler
};

}  // namespace processmanager
