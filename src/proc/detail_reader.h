#pragma once

#include <string>
#include <vector>
#include <sys/types.h>
#include "proc/process.h"

namespace processmanager {

struct FdInfo {
    int         fd_num{0};
    std::string target;   // readlink result, e.g. "/dev/pts/0", "pipe:[12345]"
};

struct MemRegion {
    unsigned long      addr_start{0};
    unsigned long      addr_end{0};
    std::string        perms;      // e.g. "r-xp"
    unsigned long long offset{0};
    std::string        dev;        // e.g. "08:01"
    unsigned long      inode{0};
    std::string        pathname;   // may be empty for anonymous mappings
};

struct ThreadInfo {
    pid_t       tid{0};
    std::string name;
    ProcessState state{ProcessState::Unknown};
    double      cpu_percent{0.0};
};

struct ProcessDetail {
    pid_t pid{0};
    pid_t ppid{0};
    std::string name;
    std::string cmdline;
    std::string username;

    std::vector<std::string> environ_vars;  // sorted KEY=VALUE pairs
    std::vector<FdInfo>      fds;           // sorted by fd number
    std::vector<MemRegion>   maps;
    std::vector<ThreadInfo>  threads;
    std::vector<pid_t>       children;      // populated externally from process list
};

class DetailReader {
public:
    // load all /proc data for pid; missing fields left empty
    static ProcessDetail read(pid_t pid, const Process& base);

private:
    static void read_environ(pid_t pid, ProcessDetail& out);
    static void read_fds(pid_t pid, ProcessDetail& out);
    static void read_maps(pid_t pid, ProcessDetail& out);
    static void read_threads(pid_t pid, ProcessDetail& out);
};

}  // namespace processmanager
