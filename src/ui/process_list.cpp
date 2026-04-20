#include "process_list.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <functional>
#include <ncurses.h>
#include <optional>
#include <unordered_map>
#include "ui/theme.h"

namespace processmanager {

void ProcessList::update(std::vector<Process> procs) {
    procs_ = std::move(procs);
    prepare_display();
}

void ProcessList::draw(int start_row, int avail_rows, int term_cols) const {
    if (avail_rows < 2) return;
    draw_column_header(start_row, term_cols);

    int list_rows = avail_rows - 1;
    int n = static_cast<int>(display_.size());

    auto& self = const_cast<ProcessList&>(*this);
    if (selected_ >= scroll_offset_ + list_rows)
        self.scroll_offset_ = selected_ - list_rows + 1;
    if (selected_ < scroll_offset_)
        self.scroll_offset_ = selected_;

    for (int i = 0; i < list_rows; ++i) {
        int idx        = scroll_offset_ + i;
        int screen_row = start_row + 1 + i;
        if (idx < n)
            draw_row(screen_row, display_[idx], idx == selected_, term_cols);
        else {
            move(screen_row, 0);
            clrtoeol();
        }
    }
}

void ProcessList::move_up() {
    if (selected_ > 0) --selected_;
}

void ProcessList::move_down() {
    int n = static_cast<int>(display_.size());
    if (selected_ < n - 1) ++selected_;
}

void ProcessList::page_up(int n) {
    selected_      = std::max(0, selected_ - n);
    scroll_offset_ = std::max(0, scroll_offset_ - n);
}

void ProcessList::page_down(int n) {
    int sz = static_cast<int>(display_.size());
    selected_ = std::min(sz - 1, selected_ + n);
}

void ProcessList::cycle_sort() {
    switch (sort_col_) {
        case SortColumn::Cpu:      sort_col_ = SortColumn::Mem;      break;
        case SortColumn::Mem:      sort_col_ = SortColumn::Pid;      break;
        case SortColumn::Pid:      sort_col_ = SortColumn::Name;     break;
        case SortColumn::Name:     sort_col_ = SortColumn::User;     break;
        case SortColumn::User:     sort_col_ = SortColumn::Runtime;  break;
        case SortColumn::Runtime:  sort_col_ = SortColumn::Priority; break;
        case SortColumn::Priority: sort_col_ = SortColumn::ReadIO;   break;
        case SortColumn::ReadIO:   sort_col_ = SortColumn::WriteIO;  break;
        case SortColumn::WriteIO:  sort_col_ = SortColumn::Cpu;      break;
    }
    prepare_display();
}

void ProcessList::toggle_sort_dir() {
    sort_desc_ = !sort_desc_;
    prepare_display();
}

void ProcessList::set_sort(SortColumn col, bool desc) {
    sort_col_  = col;
    sort_desc_ = desc;
    prepare_display();
}

SortColumn ProcessList::sort_col_from_string(const std::string& s) {
    if (s == "mem")                    return SortColumn::Mem;
    if (s == "pid")                    return SortColumn::Pid;
    if (s == "name")                   return SortColumn::Name;
    if (s == "user")                   return SortColumn::User;
    if (s == "runtime")                return SortColumn::Runtime;
    if (s == "pri" || s == "priority") return SortColumn::Priority;
    if (s == "read")                   return SortColumn::ReadIO;
    if (s == "write")                  return SortColumn::WriteIO;
    return SortColumn::Cpu;
}

std::string ProcessList::sort_col_to_string(SortColumn col) {
    switch (col) {
        case SortColumn::Mem:      return "mem";
        case SortColumn::Pid:      return "pid";
        case SortColumn::Name:     return "name";
        case SortColumn::User:     return "user";
        case SortColumn::Runtime:  return "runtime";
        case SortColumn::Priority: return "pri";
        case SortColumn::ReadIO:   return "read";
        case SortColumn::WriteIO:  return "write";
        default:                   return "cpu";
    }
}

static std::optional<SortColumn> col_for_x(int x) {
    if (x < Cols::NAME)    return SortColumn::Pid;
    if (x < Cols::USER)    return SortColumn::Name;
    if (x < Cols::CPU)     return SortColumn::User;
    if (x < Cols::MEM)     return SortColumn::Cpu;
    if (x < Cols::STATE)   return SortColumn::Mem;
    if (x < Cols::RUNTIME) return std::nullopt;   // STATE, no sort
    if (x < Cols::PRI)     return SortColumn::Runtime;
    if (x < Cols::NICE)    return SortColumn::Priority;
    if (x < Cols::READ)    return std::nullopt;   // NICE, no sort
    if (x < Cols::WRITE)   return SortColumn::ReadIO;
    return SortColumn::WriteIO;
}

void ProcessList::handle_click(int y, int x, int list_start) {
    if (y == list_start) {
        auto col = col_for_x(x);
        if (col.has_value()) {
            if (*col == sort_col_) {
                sort_desc_ = !sort_desc_;   // same column, flip direction
            } else {
                sort_col_  = *col;
                sort_desc_ = true;          // new column, default descending
            }
            prepare_display();
        }
    } else if (y > list_start) {
        int idx = (y - list_start - 1) + scroll_offset_;
        if (idx >= 0 && idx < static_cast<int>(display_.size()))
            selected_ = idx;
    }
}

void ProcessList::set_filter(const std::string& q) {
    filter_ = q;
    prepare_display();
}

void ProcessList::toggle_tree() {
    tree_mode_ = !tree_mode_;
    prepare_display();
}

const Process* ProcessList::selected_process() const {
    if (display_.empty() || selected_ < 0 ||
        selected_ >= static_cast<int>(display_.size()))
        return nullptr;
    return display_[selected_].proc;
}

std::vector<pid_t> ProcessList::children_of_selected() const {
    const Process* sel = selected_process();
    if (!sel) return {};
    std::vector<pid_t> result;
    for (const auto& p : procs_) {
        if (p.ppid == sel->pid && p.pid != sel->pid)
            result.push_back(p.pid);
    }
    return result;
}

void ProcessList::sort_procs() {
    auto cmp = [&](const Process& a, const Process& b) {
        switch (sort_col_) {
            case SortColumn::Mem:      return a.mem_mb              < b.mem_mb;
            case SortColumn::Pid:      return a.pid                 < b.pid;
            case SortColumn::Name:     return a.name                < b.name;
            case SortColumn::User:     return a.username            < b.username;
            case SortColumn::Runtime:  return a.starttime           > b.starttime; // older = larger runtime
            case SortColumn::Priority: return a.priority            < b.priority;
            case SortColumn::ReadIO:   return a.read_bytes_per_sec  < b.read_bytes_per_sec;
            case SortColumn::WriteIO:  return a.write_bytes_per_sec < b.write_bytes_per_sec;
            default:                   return a.cpu_percent         < b.cpu_percent;
        }
    };

    std::stable_sort(procs_.begin(), procs_.end(), [&](const Process& a, const Process& b) {
        return sort_desc_ ? cmp(b, a) : cmp(a, b);
    });
}

bool ProcessList::matches_filter(const Process& p) const {
    if (filter_.empty()) return true;

    auto ci_contains = [](const std::string& hay, const std::string& needle) {
        if (needle.empty()) return true;
        auto it = std::search(hay.begin(), hay.end(), needle.begin(), needle.end(),
            [](char a, char b) { return std::tolower(a) == std::tolower(b); });
        return it != hay.end();
    };

    if (ci_contains(p.name,    filter_)) return true;
    if (ci_contains(p.cmdline, filter_)) return true;
    if (std::to_string(p.pid).find(filter_) != std::string::npos) return true;
    return false;
}

void ProcessList::prepare_display() {
    sort_procs();
    display_.clear();

    if (!tree_mode_) {
        for (const auto& p : procs_) {
            if (matches_filter(p))
                display_.push_back({&p, 0});
        }
    } else {
        build_tree_display();
    }

    if (display_.empty()) {
        selected_ = scroll_offset_ = 0;
    } else {
        selected_ = std::clamp(selected_, 0, static_cast<int>(display_.size()) - 1);
    }
}

void ProcessList::build_tree_display() {
    std::unordered_map<pid_t, int> pid_to_idx;
    pid_to_idx.reserve(procs_.size());
    for (int i = 0; i < static_cast<int>(procs_.size()); ++i)
        pid_to_idx[procs_[i].pid] = i;

    std::unordered_map<pid_t, std::vector<int>> children;
    std::vector<int> roots;

    for (int i = 0; i < static_cast<int>(procs_.size()); ++i) {
        pid_t ppid = procs_[i].ppid;
        if (ppid == 0 || pid_to_idx.find(ppid) == pid_to_idx.end())
            roots.push_back(i);
        else
            children[ppid].push_back(i);
    }

    std::vector<std::pair<int,int>> stack;
    for (auto it = roots.rbegin(); it != roots.rend(); ++it)
        stack.push_back({*it, 0});

    while (!stack.empty()) {
        auto [idx, depth] = stack.back();
        stack.pop_back();

        if (matches_filter(procs_[idx]))
            display_.push_back({&procs_[idx], depth});

        auto it = children.find(procs_[idx].pid);
        if (it != children.end()) {
            for (auto cit = it->second.rbegin(); cit != it->second.rend(); ++cit)
                stack.push_back({*cit, depth + 1});
        }
    }
}

void ProcessList::draw_column_header(int row, int term_cols) const {
    attron(COLOR_PAIR(cp::ColHeader) | A_BOLD);
    move(row, 0);
    clrtoeol();

    auto hdr = [&](int col, SortColumn sc, const char* label) {
        if (sort_col_ == sc) {
            attroff(COLOR_PAIR(cp::ColHeader));
            attron(COLOR_PAIR(cp::CpuLow) | A_BOLD | A_UNDERLINE);
        }
        mvaddstr(row, col, label);
        if (sort_col_ == sc) {
            char ind[3] = { sort_desc_ ? 'v' : '^', ' ', '\0' };
            addstr(ind);
            attroff(COLOR_PAIR(cp::CpuLow) | A_BOLD | A_UNDERLINE);
            attron(COLOR_PAIR(cp::ColHeader) | A_BOLD);
        }
    };

    hdr(Cols::PID,     SortColumn::Pid,      "    PID ");
    hdr(Cols::NAME,    SortColumn::Name,     "NAME                 ");
    hdr(Cols::USER,    SortColumn::User,     "USER       ");
    hdr(Cols::CPU,     SortColumn::Cpu,      " CPU% ");
    hdr(Cols::MEM,     SortColumn::Mem,      " MEM(M) ");
    mvaddstr(row, Cols::STATE,   "S");
    hdr(Cols::RUNTIME, SortColumn::Runtime,  " RUNTIME ");
    hdr(Cols::PRI,     SortColumn::Priority, " PRI");
    mvaddstr(row, Cols::NICE,    " NI");

    if (term_cols >= Cols::NEED_IO) {
        hdr(Cols::READ,  SortColumn::ReadIO,  "  READ/s");
        if (term_cols >= Cols::WRITE + 8)
            hdr(Cols::WRITE, SortColumn::WriteIO, " WRITE/s");
    }

    if (tree_mode_) {
        // tree mode indicator
        int tpos = std::min(term_cols - 8, term_cols);
        attron(COLOR_PAIR(cp::CpuMed) | A_BOLD);
        mvaddstr(row, tpos - 8, " [TREE] ");
        attroff(COLOR_PAIR(cp::CpuMed) | A_BOLD);
    }

    attroff(COLOR_PAIR(cp::ColHeader) | A_BOLD);
}

void ProcessList::draw_row(int screen_row, const DisplayRow& dr,
                            bool selected, int term_cols) const {
    const Process& proc = *dr.proc;

    move(screen_row, 0);
    clrtoeol();

    chtype base = A_NORMAL;
    if (selected) {
        base = COLOR_PAIR(cp::Selected) | A_BOLD;
    } else if (proc.is_new) {
        base = A_BOLD;
    } else {
        switch (proc.state) {
            case ProcessState::Zombie:  base = COLOR_PAIR(cp::Zombie);  break;
            case ProcessState::Stopped: base = COLOR_PAIR(cp::Stopped); break;
            case ProcessState::Running: base = COLOR_PAIR(cp::Running); break;
            default: break;
        }
    }
    attrset(base);

    mvprintw(screen_row, Cols::PID, "%7d", proc.pid);

    {
        int max_name = 20;
        std::string prefix;
        if (dr.depth > 0) {
            int spaces = std::min(dr.depth * 2, max_name - 4);
            prefix = std::string(spaces, ' ') + "└─";
            max_name -= static_cast<int>(prefix.size());
        }
        std::string name_str = prefix + proc.name;
        mvprintw(screen_row, Cols::NAME, "%-20.20s", name_str.c_str());
    }

    mvprintw(screen_row, Cols::USER, "%-10.10s", proc.username.c_str());

    if (!selected) {
        int pair;
        if (proc.cpu_throttled) {
            pair = cp::CpuMed;  // yellow, throttle active
        } else {
            pair = proc.cpu_percent < 50.0 ? cp::CpuLow
                 : proc.cpu_percent < 80.0 ? cp::CpuMed : cp::CpuHigh;
        }
        attrset(COLOR_PAIR(pair) | A_BOLD);
    }
    mvprintw(screen_row, Cols::CPU, "%5.1f%%", proc.cpu_percent);
    if (!selected) attrset(base);

    bool mem_warn = !selected
                    && proc.mem_warn_mb.has_value()
                    && proc.mem_mb > *proc.mem_warn_mb;
    if (mem_warn) attrset(COLOR_PAIR(cp::CpuHigh) | A_BOLD);
    mvprintw(screen_row, Cols::MEM, "%7.1f", proc.mem_mb);
    if (mem_warn) attrset(base);

    char state_ch = proc.cpu_throttled ? '~' : state_to_char(proc.state);
    mvaddch(screen_row, Cols::STATE, static_cast<chtype>(state_ch));

    mvprintw(screen_row, Cols::RUNTIME, " %-8.8s", proc.runtime.c_str());

    mvprintw(screen_row, Cols::PRI,  "%4ld", proc.priority);
    mvprintw(screen_row, Cols::NICE, "%3ld", proc.nice);

    if (term_cols >= Cols::NEED_IO) {
        mvprintw(screen_row, Cols::READ, "%8s", fmt_io(proc.read_bytes_per_sec).c_str());
        if (term_cols >= Cols::WRITE + 8)
            mvprintw(screen_row, Cols::WRITE, "%8s", fmt_io(proc.write_bytes_per_sec).c_str());
    }

    attrset(A_NORMAL);
}

std::string ProcessList::fmt_io(double bps) {
    char buf[16];
    if (bps < 1.0)
        snprintf(buf, sizeof(buf), "%8s", "0");
    else if (bps < 1024.0)
        snprintf(buf, sizeof(buf), "%5.0fB/s", bps);
    else if (bps < 1024.0 * 1024.0)
        snprintf(buf, sizeof(buf), "%5.1fK/s", bps / 1024.0);
    else if (bps < 1024.0 * 1024.0 * 1024.0)
        snprintf(buf, sizeof(buf), "%5.1fM/s", bps / (1024.0 * 1024.0));
    else
        snprintf(buf, sizeof(buf), "%5.1fG/s", bps / (1024.0 * 1024.0 * 1024.0));
    return buf;
}

}  // namespace processmanager
