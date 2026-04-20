#include "process_manager.h"

#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <sched.h>
#include <sys/resource.h>

namespace processmanager {

ActionResult ProcessManager::send_signal(pid_t pid, int sig) {
    if (::kill(pid, sig) == 0)
        return {true, "Sent " + signal_name(sig) + " to PID " + std::to_string(pid)};
    return {false, signal_name(sig) + " -> PID " + std::to_string(pid)
                   + ": " + strerror(errno)};
}

ActionResult ProcessManager::renice(pid_t pid, int nice_val) {
    if (nice_val < -20 || nice_val > 19)
        return {false, "Nice value must be in range -20..19"};
    errno = 0;
    if (setpriority(PRIO_PROCESS, static_cast<id_t>(pid), nice_val) == 0)
        return {true, "PID " + std::to_string(pid)
                      + " nice=" + std::to_string(nice_val)};
    return {false, "setpriority PID " + std::to_string(pid)
                   + ": " + strerror(errno)};
}

ActionResult ProcessManager::set_affinity(pid_t pid, uint64_t cpu_mask) {
    if (cpu_mask == 0)
        return {false, "CPU mask must not be zero"};

    cpu_set_t set;
    CPU_ZERO(&set);
    for (int i = 0; i < 64; ++i)
        if (cpu_mask & (1ULL << i)) CPU_SET(i, &set);

    if (sched_setaffinity(pid, sizeof(set), &set) == 0) {
        char hex[20];
        snprintf(hex, sizeof(hex), "0x%llx",
                 static_cast<unsigned long long>(cpu_mask));
        return {true, "PID " + std::to_string(pid) + " affinity=" + hex};
    }
    return {false, "sched_setaffinity PID " + std::to_string(pid)
                   + ": " + strerror(errno)};
}

bool ProcessManager::parse_cpu_list(const std::string& s, uint64_t& mask_out) {
    if (s.empty()) return false;

    if (s.size() >= 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        try {
            mask_out = std::stoull(s, nullptr, 16);
            return mask_out != 0;
        } catch (...) { return false; }
    }

    // parse cpu list
    uint64_t result = 0;

    auto process_token = [&](const std::string& tok) -> bool {
        if (tok.empty()) return false;
        auto dash = tok.find('-');
        if (dash == std::string::npos) {
            try {
                int cpu = std::stoi(tok);
                if (cpu < 0 || cpu > 63) return false;
                result |= 1ULL << cpu;
                return true;
            } catch (...) { return false; }
        } else {
            try {
                int lo = std::stoi(tok.substr(0, dash));
                int hi = std::stoi(tok.substr(dash + 1));
                if (lo < 0 || hi > 63 || lo > hi) return false;
                for (int i = lo; i <= hi; ++i) result |= 1ULL << i;
                return true;
            } catch (...) { return false; }
        }
    };

    std::string tok;
    for (char c : s) {
        if (c == ',') {
            if (!process_token(tok)) return false;
            tok.clear();
        } else {
            tok += c;
        }
    }
    if (!process_token(tok)) return false;

    if (result == 0) return false;
    mask_out = result;
    return true;
}

std::string ProcessManager::signal_name(int sig) {
    switch (sig) {
        case SIGTERM: return "SIGTERM";
        case SIGKILL: return "SIGKILL";
        case SIGSTOP: return "SIGSTOP";
        case SIGCONT: return "SIGCONT";
        case SIGUSR1: return "SIGUSR1";
        case SIGUSR2: return "SIGUSR2";
        default: {
            char buf[16];
            snprintf(buf, sizeof(buf), "SIG%d", sig);
            return buf;
        }
    }
}

}  // namespace processmanager
