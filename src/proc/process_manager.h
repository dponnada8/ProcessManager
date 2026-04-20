#pragma once

#include <cstdint>
#include <string>
#include <sys/types.h>

namespace processmanager {

struct ActionResult {
    bool        ok;
    std::string message;
};

// thin wrapper around process-control syscalls
class ProcessManager {
public:
    // send signal; sig=0 checks existence
    static ActionResult send_signal(pid_t pid, int sig);

    // set nice value (-20..19)
    static ActionResult renice(pid_t pid, int nice_val);

    // set cpu affinity from 64-bit bitmask
    static ActionResult set_affinity(pid_t pid, uint64_t cpu_mask);

    // parse cpu list string to bitmask
    static bool parse_cpu_list(const std::string& s, uint64_t& mask_out);

    // signal name string
    static std::string signal_name(int sig);
};

}  // namespace processmanager
