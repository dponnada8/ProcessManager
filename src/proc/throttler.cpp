#include "throttler.h"

#include <algorithm>
#include <csignal>
#include <unordered_set>
#include "proc/process_manager.h"

namespace processmanager {

void Throttler::update(std::vector<Process>& procs, double refresh_sec) {
    auto now = std::chrono::steady_clock::now();

    for (auto& [pid, st] : states_) {
        if (st.stopped && now >= st.resume_at) {
            ProcessManager::send_signal(pid, SIGCONT);
            st.stopped = false;
        }
    }

    for (auto& proc : procs) {
        auto& st = states_[proc.pid];

        if (!proc.cpu_limit_percent.has_value() || *proc.cpu_limit_percent <= 0.0) {
            if (st.stopped) {
                ProcessManager::send_signal(proc.pid, SIGCONT);
                st.stopped = false;
            }
            proc.cpu_throttled = false;
            continue;
        }

        double limit = *proc.cpu_limit_percent;

        if (st.stopped) {
            st.stopped = st.stopped && (now < st.resume_at);
        } else if (proc.cpu_percent > limit) {
            // duty-cycle stop fraction: 1 - (limit / cpu_percent), clamped 50ms–90% interval
            double stop_frac  = 1.0 - (limit / proc.cpu_percent);
            double stop_ms_d  = stop_frac * refresh_sec * 1000.0;
            long long stop_ms = static_cast<long long>(
                std::clamp(stop_ms_d, 50.0, refresh_sec * 900.0));

            auto r = ProcessManager::send_signal(proc.pid, SIGSTOP);
            if (r.ok) {
                st.stopped   = true;
                st.resume_at = now + std::chrono::milliseconds(stop_ms);
            }
        }

        proc.cpu_throttled = st.stopped;
    }

    std::unordered_set<pid_t> alive;
    alive.reserve(procs.size());
    for (const auto& p : procs) alive.insert(p.pid);

    for (auto it = states_.begin(); it != states_.end(); ) {
        if (alive.find(it->first) == alive.end())
            it = states_.erase(it);
        else
            ++it;
    }
}

void Throttler::resume_all() {
    for (auto& [pid, st] : states_) {
        if (st.stopped)
            ProcessManager::send_signal(pid, SIGCONT);
    }
    states_.clear();
}

std::size_t Throttler::throttled_count() const {
    std::size_t n = 0;
    for (const auto& [pid, st] : states_)
        if (st.stopped) ++n;
    return n;
}

}  // namespace processmanager
