#pragma once

#include <cstdint>
#include <string>
#include "proc/system_stats.h"

namespace processmanager {

class Header {
public:
    // draw header; returns rows consumed
    int draw(int term_cols, const SystemSnapshot& snap);

    // compute header height
    static int calc_height(int num_cpus, int term_cols);

private:
    // draw labelled horizontal bar
    void draw_bar(int row, int col, int bar_w, double pct,
                  int bar_pair, const char* label, const char* suffix);

    // color pair for pct (green/yellow/red)
    static int cpu_pair(double pct);

    // draw aggregate cpu bar with load and uptime
    void draw_cpu_aggregate(int row, int cols, const SystemSnapshot& snap);

    // draw per-core bars; returns rows used
    int draw_cpu_cores(int start_row, int cols, const SystemSnapshot& snap);

    // draw mem and swap bars
    void draw_mem(int row, int cols, const MemSample& mem);

    static std::string fmt_uptime(uint64_t secs);
    static std::string fmt_size_mb(uint64_t kb);   // kibibytes → "NNNN.N MB"
};

}  // namespace processmanager
