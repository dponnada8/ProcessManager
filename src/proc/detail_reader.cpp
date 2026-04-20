#include "detail_reader.h"

#include <algorithm>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <dirent.h>
#include <fstream>
#include <sstream>
#include <unistd.h>
#include "proc/proc_reader.h"

namespace processmanager {

// populate detail from base process
ProcessDetail DetailReader::read(pid_t pid, const Process& base) {
    ProcessDetail out;
    out.pid      = pid;
    out.ppid     = base.ppid;
    out.name     = base.name;
    out.cmdline  = base.cmdline;
    out.username = base.username;

    read_environ(pid, out);
    read_fds(pid, out);
    read_maps(pid, out);
    read_threads(pid, out);

    return out;
}

// read sorted env vars
void DetailReader::read_environ(pid_t pid, ProcessDetail& out) {
    std::string path = "/proc/" + std::to_string(pid) + "/environ";
    std::ifstream f(path, std::ios::binary);
    if (!f.is_open()) return;

    std::string content((std::istreambuf_iterator<char>(f)),
                         std::istreambuf_iterator<char>());
    std::string cur;
    for (unsigned char c : content) {
        if (c == '\0') {
            if (!cur.empty()) { out.environ_vars.push_back(cur); cur.clear(); }
        } else {
            cur += static_cast<char>(c);
        }
    }
    if (!cur.empty()) out.environ_vars.push_back(cur);
    std::sort(out.environ_vars.begin(), out.environ_vars.end());
}

// readlink each fd entry
void DetailReader::read_fds(pid_t pid, ProcessDetail& out) {
    std::string dir_path = "/proc/" + std::to_string(pid) + "/fd";
    DIR* dir = opendir(dir_path.c_str());
    if (!dir) return;

    struct dirent* entry;
    while ((entry = readdir(dir)) != nullptr) {
        if (entry->d_name[0] == '.') continue;
        int fd_num = std::atoi(entry->d_name);
        std::string fd_path = dir_path + "/" + entry->d_name;

        char target[PATH_MAX] = {};
        ssize_t len = readlink(fd_path.c_str(), target, sizeof(target) - 1);

        FdInfo info;
        info.fd_num = fd_num;
        info.target = (len > 0) ? std::string(target, len) : "(unreadable)";
        out.fds.push_back(std::move(info));
    }
    closedir(dir);

    std::sort(out.fds.begin(), out.fds.end(),
              [](const FdInfo& a, const FdInfo& b) { return a.fd_num < b.fd_num; });
}

// parse /proc/pid/maps
void DetailReader::read_maps(pid_t pid, ProcessDetail& out) {
    std::string path = "/proc/" + std::to_string(pid) + "/maps";
    std::ifstream f(path);
    if (!f.is_open()) return;

    std::string line;
    while (std::getline(f, line)) {
        MemRegion r;
        char perms[8]{}, dev[16]{}, pathname[512]{};
        unsigned long long offset = 0;

        // format: start-end perms offset dev inode [pathname]
        int n = sscanf(line.c_str(), "%lx-%lx %7s %llx %15s %lu %511s",
                       &r.addr_start, &r.addr_end, perms,
                       &offset, dev, &r.inode, pathname);
        if (n < 5) continue;

        r.perms    = perms;
        r.offset   = offset;
        r.dev      = dev;
        r.pathname = (n >= 7) ? pathname : "";
        out.maps.push_back(std::move(r));
    }
}

// enumerate threads via /proc/pid/task
void DetailReader::read_threads(pid_t pid, ProcessDetail& out) {
    std::string task_dir = "/proc/" + std::to_string(pid) + "/task";
    DIR* dir = opendir(task_dir.c_str());
    if (!dir) return;

    struct dirent* entry;
    while ((entry = readdir(dir)) != nullptr) {
        if (entry->d_name[0] == '.') continue;
        pid_t tid = static_cast<pid_t>(std::atoi(entry->d_name));

        std::string stat_path = task_dir + "/" + entry->d_name + "/stat";
        std::ifstream f(stat_path);
        if (!f.is_open()) continue;

        Process p;
        if (!ProcReader::parse_stat_stream(f, p)) continue;

        ThreadInfo t;
        t.tid         = tid;
        t.name        = p.name;
        t.state       = p.state;
        t.cpu_percent = 0.0;  // per-thread CPU% requires two snapshots; show 0 for now
        out.threads.push_back(std::move(t));
    }
    closedir(dir);

    std::sort(out.threads.begin(), out.threads.end(),
              [](const ThreadInfo& a, const ThreadInfo& b) { return a.tid < b.tid; });
}

}  // namespace processmanager
