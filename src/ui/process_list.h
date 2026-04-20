#pragma once

#include <string>
#include <vector>
#include <functional>
#include "proc/process.h"

namespace processmanager {

// column start positions in characters
namespace Cols {
    constexpr int PID      = 0;
    constexpr int NAME     = 8;
    constexpr int USER     = 29;
    constexpr int CPU      = 40;
    constexpr int MEM      = 47;
    constexpr int STATE    = 55;
    constexpr int RUNTIME  = 57;
    constexpr int PRI      = 67;
    constexpr int NICE     = 72;
    constexpr int READ     = 76;
    constexpr int WRITE    = 85;
    constexpr int NEED_IO  = 84;
}

enum class SortColumn { Cpu, Mem, Pid, Name, User, Runtime, Priority, ReadIO, WriteIO };

class ProcessList {
public:
    void update(std::vector<Process> procs);
    void draw(int start_row, int avail_rows, int term_cols) const;

    void move_up();
    void move_down();
    void page_up(int n);
    void page_down(int n);

    void cycle_sort();
    void toggle_sort_dir();
    void set_sort(SortColumn col, bool desc);
    SortColumn sort_col()  const { return sort_col_; }
    bool       sort_desc() const { return sort_desc_; }

    static SortColumn  sort_col_from_string(const std::string& s);
    static std::string sort_col_to_string(SortColumn col);

    void handle_click(int y, int x, int list_start);
    void set_filter(const std::string& q);

    void toggle_tree();
    bool tree_mode() const { return tree_mode_; }

    int            selected_idx()     const { return selected_; }
    const Process* selected_process() const;
    int            display_size()     const { return static_cast<int>(display_.size()); }

    std::vector<pid_t> children_of_selected() const;

private:
    struct DisplayRow {
        const Process* proc;
        int depth{0};  // 0 in flat mode; indentation level in tree mode
    };

    void prepare_display();
    void sort_procs();
    bool matches_filter(const Process& p) const;
    void build_tree_display();

    void draw_column_header(int row, int term_cols) const;
    void draw_row(int screen_row, const DisplayRow& dr,
                  bool selected, int term_cols) const;

    static std::string fmt_io(double bps);

    std::vector<Process>     procs_;    // full snapshot, sorted in-place
    std::vector<DisplayRow>  display_;  // filtered / tree-ordered view

    int        selected_{0};
    int        scroll_offset_{0};
    SortColumn sort_col_{SortColumn::Cpu};
    bool       sort_desc_{true};
    std::string filter_;
    bool       tree_mode_{false};
};

}  // namespace processmanager
