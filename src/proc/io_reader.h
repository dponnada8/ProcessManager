#pragma once

#include "process.h"

#include <istream>
#include <unordered_map>

namespace processmanager {

// reads /proc/pid/io and computes per-second throughput
class IOReader {
public:
    // read raw byte counts into proc
    bool read(pid_t pid, Process& proc);

    // compute bytes/sec from stored previous snapshot
    void calc_rates(pid_t pid, Process& proc, double elapsed_sec);

    // store current snapshot for next diff
    void update_prev(pid_t pid, unsigned long long read_bytes,
                     unsigned long long write_bytes);

    // remove dead pids from cache
    void purge(const std::vector<pid_t>& active_pids);

    // testable parser
    static bool parse_io_stream(std::istream& in,
                                unsigned long long& read_bytes,
                                unsigned long long& write_bytes);

private:
    struct PrevIO {
        unsigned long long read_bytes{0};
        unsigned long long write_bytes{0};
    };
    std::unordered_map<pid_t, PrevIO> prev_;
};

}  // namespace processmanager
