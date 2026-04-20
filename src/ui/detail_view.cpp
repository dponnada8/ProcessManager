#include "detail_view.h"

#include <algorithm>
#include <cstdio>
#include <ncurses.h>
#include "ui/theme.h"

namespace processmanager {

void DetailView::open(const ProcessDetail& detail, const std::vector<pid_t>& children) {
    last_detail_   = detail;
    last_children_ = children;
    scroll_        = 0;
    visible_       = true;
    last_cols_     = 0;  // force re-render on first draw
}

void DetailView::close() {
    visible_ = false;
    lines_.clear();
}

bool DetailView::handle_key(int ch) {
    if (!visible_) return false;
    switch (ch) {
        case 27: case 'q': case 'Q':
            close();
            return true;
        case KEY_UP:   case 'k':
            if (scroll_ > 0) --scroll_;
            return true;
        case KEY_DOWN: case 'j':
            ++scroll_;  // clamped in draw()
            return true;
        case KEY_PPAGE:
            scroll_ = std::max(0, scroll_ - 10);
            return true;
        case KEY_NPAGE:
            scroll_ += 10;
            return true;
        case KEY_HOME:
            scroll_ = 0;
            return true;
        default:
            return true;  // absorb all keys while detail is open
    }
}

void DetailView::draw(int term_rows, int term_cols) const {
    if (!visible_) return;

    if (term_cols != last_cols_) {
        const_cast<DetailView*>(this)->render_lines(last_detail_, last_children_, term_cols);
        const_cast<DetailView*>(this)->last_cols_ = term_cols;
    }

    int content_rows = term_rows - 2;  // title + status bar
    int max_scroll   = std::max(0, static_cast<int>(lines_.size()) - content_rows);
    const_cast<DetailView*>(this)->scroll_ = std::clamp(scroll_, 0, max_scroll);

    attron(COLOR_PAIR(cp::Selected) | A_BOLD);
    move(0, 0);
    clrtoeol();

    char title[256];
    snprintf(title, sizeof(title), " Detail: %s  PID %d  PPID %d  USER %s",
             last_detail_.name.c_str(), last_detail_.pid,
             last_detail_.ppid, last_detail_.username.c_str());
    mvaddnstr(0, 0, title, term_cols);
    attroff(COLOR_PAIR(cp::Selected) | A_BOLD);

    for (int row = 0; row < content_rows; ++row) {
        int line_idx = scroll_ + row;
        move(row + 1, 0);
        clrtoeol();
        if (line_idx < static_cast<int>(lines_.size())) {
            const std::string& l = lines_[line_idx];
            // section headers marked with \x01 prefix
            if (!l.empty() && l[0] == '\x01') {
                attron(COLOR_PAIR(cp::HeaderLbl) | A_BOLD);
                mvaddnstr(row + 1, 0, l.c_str() + 1, term_cols);
                attroff(COLOR_PAIR(cp::HeaderLbl) | A_BOLD);
            } else {
                mvaddnstr(row + 1, 0, l.c_str(), term_cols);
            }
        }
    }

    attron(A_REVERSE);
    move(term_rows - 1, 0);
    clrtoeol();

    char status[256];
    snprintf(status, sizeof(status),
             "  Esc/q: close   ↑↓/j/k: scroll   PgUp/PgDn: page   "
             "line %d/%d",
             scroll_ + 1, static_cast<int>(lines_.size()));
    mvaddnstr(term_rows - 1, 0, status, term_cols);
    attroff(A_REVERSE);

    refresh();
}

// section header lines use '\x01' prefix for color detection
void DetailView::section(const std::string& title) {
    lines_.push_back("");
    lines_.push_back("\x01-- " + title + " --");
}

void DetailView::line(const std::string& text) {
    lines_.push_back(text);
}

void DetailView::line_kv(const std::string& key, const std::string& val) {
    lines_.push_back("  " + key + ": " + val);
}

void DetailView::render_lines(const ProcessDetail& d,
                               const std::vector<pid_t>& children, int cols) {
    lines_.clear();
    (void)cols;

    section("COMMAND LINE");
    line("  " + (d.cmdline.empty() ? "(kernel thread)" : d.cmdline));

    section("PARENT / CHILDREN");
    line_kv("Parent PID", std::to_string(d.ppid));
    if (children.empty()) {
        line("  Children: none");
    } else {
        std::string ch_str;
        for (pid_t c : children) {
            if (!ch_str.empty()) ch_str += ", ";
            ch_str += std::to_string(c);
        }
        line("  Children: " + ch_str);
    }

    char buf[256];
    snprintf(buf, sizeof(buf), "THREADS  (%d)", static_cast<int>(d.threads.size()));
    section(buf);
    if (d.threads.empty()) {
        line("  (no threads readable)");
    } else {
        line("  " + std::string(6, ' ') + "TID    STATE  NAME");
        line("  " + std::string(6, ' ') + "───    ─────  ────");
        for (const auto& t : d.threads) {
            snprintf(buf, sizeof(buf), "  %8d   %c      %s",
                     t.tid, state_to_char(t.state), t.name.c_str());
            line(buf);
        }
    }

    snprintf(buf, sizeof(buf), "FILE DESCRIPTORS  (%d open)", static_cast<int>(d.fds.size()));
    section(buf);
    if (d.fds.empty()) {
        line("  (none or permission denied)");
    } else {
        for (const auto& fd : d.fds) {
            snprintf(buf, sizeof(buf), "  %4d  →  %s", fd.fd_num, fd.target.c_str());
            line(buf);
        }
    }

    snprintf(buf, sizeof(buf), "MEMORY MAP  (%d regions)", static_cast<int>(d.maps.size()));
    section(buf);
    if (d.maps.empty()) {
        line("  (not readable)");
    } else {
        for (const auto& r : d.maps) {
            snprintf(buf, sizeof(buf), "  %016lx─%016lx  %s  %s",
                     r.addr_start, r.addr_end, r.perms.c_str(),
                     r.pathname.empty() ? "[anon]" : r.pathname.c_str());
            line(buf);
        }
    }

    snprintf(buf, sizeof(buf), "ENVIRONMENT  (%d variables)", static_cast<int>(d.environ_vars.size()));
    section(buf);
    if (d.environ_vars.empty()) {
        line("  (not readable)");
    } else {
        for (const auto& ev : d.environ_vars) {
            line("  " + ev);
        }
    }

    line("");  // trailing blank
}

}  // namespace processmanager
