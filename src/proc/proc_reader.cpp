#include "proc_reader.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <dirent.h>
#include <fstream>
#include <pwd.h>
#include <sstream>
#include <stdexcept>
#include <unistd.h>

namespace processmanager {

ProcReader::ProcReader()
    : num_cpus_(static_cast<int>(sysconf(_SC_NPROCESSORS_ONLN)))
    , page_size_(sysconf(_SC_PAGESIZE))
    , hz_(sysconf(_SC_CLK_TCK))
{
    if (num_cpus_ < 1)  num_cpus_  = 1;
    if (page_size_ < 1) page_size_ = 4096;
    if (hz_ < 1)        hz_        = 100;
    read_boot_time();
}

std::vector<Process> ProcReader::snapshot() {
    auto now = std::chrono::steady_clock::now();
    double elapsed = 0.0;
    if (!first_snapshot_) {
        elapsed = std::chrono::duration<double>(now - last_tick_).count();
    }
    last_tick_ = now;
    first_snapshot_ = false;

    unsigned long long uptime_jiffies = 0;
    {
        std::ifstream f("/proc/uptime");
        double uptime_sec = 0.0;
        f >> uptime_sec;
        uptime_jiffies = static_cast<unsigned long long>(uptime_sec * hz_);
    }

    std::vector<Process> procs;
    procs.reserve(512);

    DIR* dir = opendir("/proc");
    if (!dir) return procs;

    struct dirent* entry;
    while ((entry = readdir(dir)) != nullptr) {
        const char* d = entry->d_name;
        bool all_digits = (d[0] != '\0');
        for (const char* p = d; *p; ++p) {
            if (*p < '0' || *p > '9') { all_digits = false; break; }
        }
        if (!all_digits) continue;

        pid_t pid = static_cast<pid_t>(std::atoi(d));
        Process proc;
        if (!parse_stat(pid, proc)) continue;
        parse_status(pid, proc);
        parse_cmdline(pid, proc);

        if (elapsed > 0.0) {
            auto it = prev_.find(pid);
            if (it != prev_.end()) {
                double delta = static_cast<double>(proc.utime + proc.stime)
                             - static_cast<double>(it->second.utime + it->second.stime);
                proc.cpu_percent = std::max(0.0, (delta / hz_) / elapsed * 100.0);
            }
        }

        proc.mem_mb = static_cast<double>(proc.rss_pages) * page_size_ / (1024.0 * 1024.0);

        proc.runtime = format_runtime(proc.starttime, uptime_jiffies, hz_);

        auto pit = prev_.find(pid);
        if (pit == prev_.end()) {
            proc.is_new    = true;
            proc.new_ticks = 3;
        } else if (pit->second.new_ticks > 0) {
            proc.new_ticks = pit->second.new_ticks - 1;
            proc.is_new    = (proc.new_ticks > 0);
        }

        procs.push_back(std::move(proc));
    }
    closedir(dir);

    prev_.clear();
    for (const auto& p : procs) {
        prev_[p.pid] = { p.utime, p.stime, p.read_bytes, p.write_bytes, p.new_ticks };
    }

    return procs;
}

bool ProcReader::parse_stat(pid_t pid, Process& proc) {
    std::string path = "/proc/" + std::to_string(pid) + "/stat";
    std::ifstream f(path);
    if (!f.is_open()) return false;
    return parse_stat_stream(f, proc);
}

bool ProcReader::parse_status(pid_t pid, Process& proc) {
    std::string path = "/proc/" + std::to_string(pid) + "/status";
    std::ifstream f(path);
    if (!f.is_open()) return false;
    return parse_status_stream(f, proc);
}

bool ProcReader::parse_cmdline(pid_t pid, Process& proc) {
    std::string path = "/proc/" + std::to_string(pid) + "/cmdline";
    std::ifstream f(path, std::ios::binary);
    if (!f.is_open()) return false;
    return parse_cmdline_stream(f, proc);
}

bool ProcReader::parse_stat_stream(std::istream& in, Process& proc) {
    std::string line;
    if (!std::getline(in, line)) return false;

    // comm sits between first '(' and last ')' to handle embedded parens
    auto comm_start = line.find('(');
    auto comm_end   = line.rfind(')');
    if (comm_start == std::string::npos || comm_end == std::string::npos) return false;

    proc.pid  = static_cast<pid_t>(std::stoi(line.substr(0, comm_start)));
    proc.name = line.substr(comm_start + 1, comm_end - comm_start - 1);

    if (comm_end + 2 > line.size()) return false;
    std::istringstream rest(line.substr(comm_end + 2));

    char state_c;
    int  ppid;
    // fields: state ppid pgrp session tty_nr tpgid flags
    //         minflt cminflt majflt cmajflt
    //         utime stime cutime cstime
    //         priority nice num_threads itrealvalue
    //         starttime vsize rss
    int  pgrp, session, tty_nr, tpgid;
    unsigned int flags;
    unsigned long minflt, cminflt, majflt, cmajflt;
    unsigned long long utime, stime;
    long cutime, cstime, priority, nice, num_threads;
    long long itrealvalue;
    unsigned long long starttime;
    unsigned long vsize;
    long rss;

    rest >> state_c >> ppid >> pgrp >> session >> tty_nr >> tpgid >> flags
         >> minflt >> cminflt >> majflt >> cmajflt
         >> utime >> stime >> cutime >> cstime
         >> priority >> nice >> num_threads >> itrealvalue
         >> starttime >> vsize >> rss;

    if (rest.fail()) return false;

    proc.ppid        = static_cast<pid_t>(ppid);
    proc.utime       = utime;
    proc.stime       = stime;
    proc.starttime   = starttime;
    proc.priority    = priority;
    proc.nice        = nice;
    proc.num_threads = static_cast<int>(num_threads);
    proc.rss_pages   = rss;

    switch (state_c) {
        case 'R': proc.state = ProcessState::Running;  break;
        case 'S': proc.state = ProcessState::Sleeping; break;
        case 'D': proc.state = ProcessState::DiskWait; break;
        case 'Z': proc.state = ProcessState::Zombie;   break;
        case 'T': case 't': proc.state = ProcessState::Stopped; break;
        default:  proc.state = ProcessState::Unknown;  break;
    }

    return true;
}

bool ProcReader::parse_status_stream(std::istream& in, Process& proc) {
    std::string line;
    while (std::getline(in, line)) {
        if (line.compare(0, 4, "Uid:") == 0) {
            std::istringstream ss(line.substr(4));
            uid_t uid = 0;
            ss >> uid;
            struct passwd* pw = getpwuid(uid);
            proc.username = pw ? pw->pw_name : std::to_string(uid);
            return true;
        }
    }
    return false;
}

bool ProcReader::parse_cmdline_stream(std::istream& in, Process& proc) {
    std::string content((std::istreambuf_iterator<char>(in)),
                         std::istreambuf_iterator<char>());
    if (content.empty()) return true;  // kernel thread, no cmdline

    // split on null bytes
    std::string current;
    for (unsigned char c : content) {
        if (c == '\0') {
            if (!current.empty()) {
                proc.argv.push_back(current);
                current.clear();
            }
        } else {
            current += static_cast<char>(c);
        }
    }
    if (!current.empty()) proc.argv.push_back(current);

    for (std::size_t i = 0; i < proc.argv.size(); ++i) {
        if (i) proc.cmdline += ' ';
        proc.cmdline += proc.argv[i];
    }
    return true;
}

std::string ProcReader::format_runtime(unsigned long long starttime_jiffies,
                                       unsigned long long uptime_jiffies,
                                       long hz) {
    if (hz <= 0 || starttime_jiffies > uptime_jiffies) return "0s";

    unsigned long long running_jiffies = uptime_jiffies - starttime_jiffies;
    unsigned long long secs = running_jiffies / static_cast<unsigned long long>(hz);

    unsigned long long days  = secs / 86400;
    unsigned long long hours = (secs % 86400) / 3600;
    unsigned long long mins  = (secs % 3600)  / 60;
    unsigned long long rem   = secs % 60;

    char buf[32];
    if (days > 0)
        snprintf(buf, sizeof(buf), "%llud%02lluh", days, hours);
    else if (hours > 0)
        snprintf(buf, sizeof(buf), "%lluh%02llum", hours, mins);
    else if (mins > 0)
        snprintf(buf, sizeof(buf), "%llum%02llus", mins, rem);
    else
        snprintf(buf, sizeof(buf), "%llus", rem);

    return buf;
}

void ProcReader::read_boot_time() {
    std::ifstream f("/proc/stat");
    if (!f.is_open()) return;
    std::string line;
    while (std::getline(f, line)) {
        if (line.compare(0, 6, "btime ") == 0) {
            boot_time_sec_ = std::stoull(line.substr(6));
            return;
        }
    }
}

}  // namespace processmanager
