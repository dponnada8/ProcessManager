#include "header.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ncurses.h>
#include "ui/theme.h"

namespace processmanager {

int Header::draw(int term_cols, const SystemSnapshot& snap) {
    int row = 0;

    draw_cpu_aggregate(row++, term_cols, snap);

    if (snap.cpus.size() > 1) {
        row += draw_cpu_cores(row, term_cols, snap);
    }

    draw_mem(row++, term_cols, snap.mem);

    return row;
}

int Header::calc_height(int num_cpus, int term_cols) {
    int rows = 2;  // aggregate line + mem/swap line
    if (num_cpus > 1) {
        int cpus_per_row = std::max(1, term_cols / 30);
        rows += (num_cpus + cpus_per_row - 1) / cpus_per_row;
    }
    return rows;
}

void Header::draw_bar(int row, int col, int bar_w, double pct,
                      int bar_pair, const char* label, const char* suffix) {
    int filled = static_cast<int>(pct / 100.0 * bar_w + 0.5);
    filled = std::clamp(filled, 0, bar_w);

    attron(COLOR_PAIR(cp::HeaderLbl) | A_BOLD);
    mvaddstr(row, col, label);
    attroff(COLOR_PAIR(cp::HeaderLbl) | A_BOLD);
    col += static_cast<int>(strlen(label));

    mvaddch(row, col++, '[');

    attron(COLOR_PAIR(bar_pair) | A_BOLD);
    for (int i = 0; i < filled; i++) mvaddch(row, col + i, '|');
    attroff(COLOR_PAIR(bar_pair) | A_BOLD);

    for (int i = filled; i < bar_w; i++) mvaddch(row, col + i, ' ');
    col += bar_w;

    mvaddch(row, col++, ']');
    mvaddstr(row, col, suffix);
}

int Header::cpu_pair(double pct) {
    if (pct < 50.0) return cp::CpuLow;
    if (pct < 80.0) return cp::CpuMed;
    return cp::CpuHigh;
}

void Header::draw_cpu_aggregate(int row, int cols, const SystemSnapshot& snap) {
    int bar_w = std::min(40, cols / 3);
    double pct = snap.cpus.empty() ? 0.0 : snap.cpus[0].percent;

    char suffix[32];
    snprintf(suffix, sizeof(suffix), " %5.1f%%", pct);
    draw_bar(row, 0, bar_w, pct, cpu_pair(pct), "CPU", suffix);

    char right[128];
    snprintf(right, sizeof(right),
             "Tasks:%3d  Load:%.2f %.2f %.2f  Up:%s",
             snap.total_procs,
             snap.load_1, snap.load_5, snap.load_15,
             fmt_uptime(snap.uptime_sec).c_str());

    int rlen = static_cast<int>(strlen(right));
    int rpos = cols - rlen - 1;
    if (rpos > bar_w + static_cast<int>(strlen("CPU")) + 3 + 8)
        mvaddstr(row, rpos, right);
}

int Header::draw_cpu_cores(int start_row, int cols, const SystemSnapshot& snap) {
    // Each per-core bar: " N[||||||||||] xx.x% ", aim for ~28 chars each
    constexpr int BAR_SLOT = 28;
    int per_row = std::max(1, cols / BAR_SLOT);
    int bar_w   = std::max(8, (cols / per_row) - 12); // inner bar width

    int row      = start_row;
    int col      = 0;
    int in_row   = 0;

    // cpus[0] is aggregate; per-core entries start at index 1
    for (std::size_t i = 1; i < snap.cpus.size(); ++i) {
        const auto& c = snap.cpus[i];

        char label[8];
        snprintf(label, sizeof(label), "%2d", c.core_id);

        char suffix[16];
        snprintf(suffix, sizeof(suffix), " %4.1f%%", c.percent);

        draw_bar(row, col, bar_w, c.percent, cpu_pair(c.percent), label, suffix);

        col += bar_w + static_cast<int>(strlen(label)) + 2 + static_cast<int>(strlen(suffix)) + 1;
        ++in_row;

        if (in_row >= per_row) {
            in_row = 0;
            col    = 0;
            ++row;
        }
    }

    if (in_row > 0) ++row; // partial last row

    return row - start_row;
}

void Header::draw_mem(int row, int cols, const MemSample& mem) {
    int half = cols / 2 - 2;
    int bar_w = std::max(8, half - 28);

    char mem_suffix[48];
    snprintf(mem_suffix, sizeof(mem_suffix), " %s/%s (%.1f%%)",
             fmt_size_mb(mem.used_kb).c_str(),
             fmt_size_mb(mem.total_kb).c_str(),
             mem.used_percent);

    int mem_pair = mem.used_percent < 50.0 ? cp::CpuLow
                 : mem.used_percent < 80.0 ? cp::CpuMed
                 : cp::CpuHigh;
    draw_bar(row, 0, bar_w, mem.used_percent, mem_pair, "Mem", mem_suffix);

    char swp_suffix[48];
    snprintf(swp_suffix, sizeof(swp_suffix), " %s/%s (%.1f%%)",
             fmt_size_mb(mem.swap_used_kb).c_str(),
             fmt_size_mb(mem.swap_total_kb).c_str(),
             mem.swap_percent);

    int swp_col = cols / 2 + 1;
    draw_bar(row, swp_col, bar_w, mem.swap_percent, cp::SwapBar, "Swp", swp_suffix);
}

std::string Header::fmt_uptime(uint64_t secs) {
    uint64_t d = secs / 86400;
    uint64_t h = (secs % 86400) / 3600;
    uint64_t m = (secs % 3600)  / 60;
    char buf[32];
    if (d > 0)
        snprintf(buf, sizeof(buf), "%llud%02lluh%02llum",
                 (unsigned long long)d, (unsigned long long)h, (unsigned long long)m);
    else if (h > 0)
        snprintf(buf, sizeof(buf), "%lluh%02llum",
                 (unsigned long long)h, (unsigned long long)m);
    else
        snprintf(buf, sizeof(buf), "%llum%02llus",
                 (unsigned long long)m, (unsigned long long)(secs % 60));
    return buf;
}

std::string Header::fmt_size_mb(uint64_t kb) {
    double mb = static_cast<double>(kb) / 1024.0;
    char buf[24];
    if (mb >= 10000.0)
        snprintf(buf, sizeof(buf), "%6.0fMB", mb);
    else
        snprintf(buf, sizeof(buf), "%6.1fMB", mb);
    return buf;
}

}  // namespace processmanager
