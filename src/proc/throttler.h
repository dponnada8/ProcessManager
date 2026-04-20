#pragma once

#include <chrono>
#include <unordered_map>
#include <vector>
#include <sys/types.h>
#include "proc/process.h"

namespace processmanager {

// Enforces per-process CPU caps via SIGSTOP/SIGCONT duty cycling.
class Throttler {
public:
    void update(std::vector<Process>& procs, double refresh_sec);
    void resume_all();
    std::size_t throttled_count() const;

private:
    struct ThrottleState {
        bool stopped{false};
        std::chrono::steady_clock::time_point resume_at;
    };

    std::unordered_map<pid_t, ThrottleState> states_;
};

}  // namespace processmanager
