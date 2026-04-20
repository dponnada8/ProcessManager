#include "io_reader.h"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <string>

namespace processmanager {

bool IOReader::read(pid_t pid, Process& proc) {
    std::string path = "/proc/" + std::to_string(pid) + "/io";
    std::ifstream f(path);
    if (!f.is_open()) return false;  // EPERM, process gone, etc.
    return parse_io_stream(f, proc.read_bytes, proc.write_bytes);
}

void IOReader::calc_rates(pid_t pid, Process& proc, double elapsed_sec) {
    if (elapsed_sec <= 0.0) {
        proc.read_bytes_per_sec  = 0.0;
        proc.write_bytes_per_sec = 0.0;
        return;
    }
    auto it = prev_.find(pid);
    if (it == prev_.end()) {
        proc.read_bytes_per_sec  = 0.0;
        proc.write_bytes_per_sec = 0.0;
        return;
    }
    // clamp negative deltas to zero
    auto delta_r = static_cast<long long>(proc.read_bytes)  - static_cast<long long>(it->second.read_bytes);
    auto delta_w = static_cast<long long>(proc.write_bytes) - static_cast<long long>(it->second.write_bytes);

    proc.read_bytes_per_sec  = std::max(0.0, static_cast<double>(delta_r) / elapsed_sec);
    proc.write_bytes_per_sec = std::max(0.0, static_cast<double>(delta_w) / elapsed_sec);
}

void IOReader::update_prev(pid_t pid, unsigned long long read_bytes,
                           unsigned long long write_bytes) {
    prev_[pid] = { read_bytes, write_bytes };
}

void IOReader::purge(const std::vector<pid_t>& active_pids) {
    std::vector<pid_t> sorted = active_pids;
    std::sort(sorted.begin(), sorted.end());

    for (auto it = prev_.begin(); it != prev_.end(); ) {
        if (!std::binary_search(sorted.begin(), sorted.end(), it->first))
            it = prev_.erase(it);
        else
            ++it;
    }
}

bool IOReader::parse_io_stream(std::istream& in,
                               unsigned long long& read_bytes,
                               unsigned long long& write_bytes) {
    read_bytes  = 0;
    write_bytes = 0;
    bool got_r = false, got_w = false;

    std::string line;
    while (std::getline(in, line)) {
        if (line.compare(0, 11, "read_bytes:") == 0) {
            std::istringstream ss(line.substr(11));
            ss >> read_bytes;
            got_r = true;
        } else if (line.compare(0, 12, "write_bytes:") == 0) {
            std::istringstream ss(line.substr(12));
            ss >> write_bytes;
            got_w = true;
        }
        if (got_r && got_w) break;
    }
    return got_r && got_w;
}

}  // namespace processmanager
