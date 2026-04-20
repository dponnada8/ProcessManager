#include "system_stats.h"

#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <unistd.h>

namespace processmanager {

SystemStatsReader::SystemStatsReader()
    : num_cpus_(static_cast<int>(sysconf(_SC_NPROCESSORS_ONLN)))
{
    if (num_cpus_ < 1) num_cpus_ = 1;
}

SystemSnapshot SystemStatsReader::read() {
    SystemSnapshot snap;
    read_cpu(snap);
    read_mem(snap);
    read_loadavg(snap);
    read_uptime(snap);
    first_read_ = false;
    return snap;
}

void SystemStatsReader::read_cpu(SystemSnapshot& snap) {
    std::ifstream f("/proc/stat");
    if (!f.is_open()) return;

    std::vector<CpuSample> current;
    std::string line;

    while (std::getline(f, line)) {
        if (line.compare(0, 3, "cpu") != 0) {
            if (line.compare(0, 13, "procs_running") == 0) {
                std::istringstream ss(line.substr(13));
                ss >> snap.running_procs;
            }
            continue;
        }

        std::istringstream ss(line);
        std::string label;
        ss >> label;

        CpuSample s;
        if (label == "cpu") {
            s.core_id = -1;
        } else {
            s.core_id = std::stoi(label.substr(3));
        }
        ss >> s.user >> s.nice >> s.system >> s.idle
           >> s.iowait >> s.irq >> s.softirq >> s.steal;

        current.push_back(s);
    }

    if (!first_read_ && !prev_cpus_.empty()) {
        for (std::size_t i = 0; i < current.size() && i < prev_cpus_.size(); ++i) {
            uint64_t delta_total  = current[i].total()  - prev_cpus_[i].total();
            uint64_t delta_active = current[i].active() - prev_cpus_[i].active();
            if (delta_total > 0)
                current[i].percent = 100.0 * static_cast<double>(delta_active)
                                           / static_cast<double>(delta_total);
        }
    }

    prev_cpus_ = current;
    snap.cpus  = std::move(current);
    snap.total_procs = static_cast<int>(snap.cpus.size());  // approximation; overridden by caller
}

void SystemStatsReader::read_mem(SystemSnapshot& snap) {
    std::ifstream f("/proc/meminfo");
    if (!f.is_open()) return;

    uint64_t mem_free_kb = 0, buffers_kb = 0, cached_kb = 0;
    bool got_total = false, got_free = false, got_avail = false;
    bool got_swap_total = false, got_swap_free = false;

    std::string line;
    while (std::getline(f, line)) {
        auto parse_kb = [&](const char* prefix, uint64_t& out) -> bool {
            std::size_t len = strlen(prefix);
            if (line.compare(0, len, prefix) != 0) return false;
            std::istringstream ss(line.substr(len));
            ss >> out;
            return true;
        };

        if (parse_kb("MemTotal:",     snap.mem.total_kb))     { got_total = true; }
        else if (parse_kb("MemFree:",  mem_free_kb))          { got_free  = true; }
        else if (parse_kb("MemAvailable:", snap.mem.available_kb)) { got_avail = true; }
        else if (parse_kb("Buffers:",  buffers_kb))           {}
        else if (parse_kb("Cached:",   cached_kb))            {}
        else if (parse_kb("SwapTotal:", snap.mem.swap_total_kb)) { got_swap_total = true; }
        else if (parse_kb("SwapFree:", snap.mem.swap_free_kb))   { got_swap_free  = true; }

        if (got_total && got_free && got_avail && got_swap_total && got_swap_free) break;
    }

    if (snap.mem.total_kb > 0) {
        snap.mem.used_kb      = snap.mem.total_kb - snap.mem.available_kb;
        snap.mem.used_percent = 100.0 * static_cast<double>(snap.mem.used_kb)
                                      / static_cast<double>(snap.mem.total_kb);
    }
    if (snap.mem.swap_total_kb > 0) {
        snap.mem.swap_used_kb  = snap.mem.swap_total_kb - snap.mem.swap_free_kb;
        snap.mem.swap_percent  = 100.0 * static_cast<double>(snap.mem.swap_used_kb)
                                       / static_cast<double>(snap.mem.swap_total_kb);
    }
}

void SystemStatsReader::read_loadavg(SystemSnapshot& snap) {
    std::ifstream f("/proc/loadavg");
    if (!f.is_open()) return;
    f >> snap.load_1 >> snap.load_5 >> snap.load_15;
}

void SystemStatsReader::read_uptime(SystemSnapshot& snap) {
    std::ifstream f("/proc/uptime");
    if (!f.is_open()) return;
    double uptime_sec = 0.0;
    f >> uptime_sec;
    snap.uptime_sec = static_cast<uint64_t>(uptime_sec);
}

}  // namespace processmanager
