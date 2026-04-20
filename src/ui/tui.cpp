#include "tui.h"

#include <algorithm>
#include <csignal>
#include <cstdint>
#include <ncurses.h>
#include "proc/detail_reader.h"
#include "ui/theme.h"

namespace processmanager {

volatile sig_atomic_t TUI::quit_flag_ = 0;

void TUI::on_signal(int sig) {
    if (sig == SIGINT || sig == SIGTERM) quit_flag_ = 1;
}

TUI::TUI(const StartupArgs& args) {
    config_ = Config::load();

    if (args.sort)    config_.app().sort_column      = *args.sort;
    if (args.refresh) config_.app().refresh_rate_sec = *args.refresh;
    if (args.theme)   config_.app().theme             = *args.theme;

    init_ncurses();

    process_list_.set_sort(
        ProcessList::sort_col_from_string(config_.app().sort_column),
        config_.app().sort_descending);
}

TUI::~TUI() {
    config_.app().sort_column     = ProcessList::sort_col_to_string(process_list_.sort_col());
    config_.app().sort_descending = process_list_.sort_desc();
    config_.app().theme           = (Theme::current() == ThemeType::Light ? "light" : "dark");
    try { config_.save(); } catch (...) {}

    throttler_.resume_all();
    cleanup_ncurses();
}

void TUI::run() {
    int refresh_ms = static_cast<int>(config_.app().refresh_rate_sec * 1000.0);

    while (running_) {
        if (quit_flag_) break;

        update_data();
        render();

        auto tick_start = std::chrono::steady_clock::now();
        while (running_ && !quit_flag_) {
            auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - tick_start).count();
            if (elapsed_ms >= refresh_ms) break;

            int wait = static_cast<int>(std::min((long long)(refresh_ms - elapsed_ms), 50LL));
            timeout(wait);
            int ch = getch();
            if (ch == ERR) continue;

            handle_input(ch);
            render();
        }
    }
}

void TUI::init_ncurses() {
    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    curs_set(0);
    set_escdelay(25);

    mousemask(ALL_MOUSE_EVENTS | REPORT_MOUSE_POSITION, nullptr);
    mouseinterval(0);

    Theme::init(config_.app().theme == "light" ? ThemeType::Light : ThemeType::Dark);

    std::signal(SIGINT,  on_signal);
    std::signal(SIGTERM, on_signal);

    getmaxyx(stdscr, term_rows_, term_cols_);
    header_height_ = Header::calc_height(proc_reader_.num_cpus(), term_cols_);
}

void TUI::cleanup_ncurses() {
    endwin();
}

void TUI::update_data() {
    auto now = std::chrono::steady_clock::now();
    double elapsed = 0.0;
    if (!first_update_)
        elapsed = std::chrono::duration<double>(now - last_update_).count();
    last_update_  = now;
    first_update_ = false;

    auto procs = proc_reader_.snapshot();

    std::vector<pid_t> active_pids;
    active_pids.reserve(procs.size());
    for (auto& p : procs) {
        io_reader_.read(p.pid, p);
        io_reader_.calc_rates(p.pid, p, elapsed);
        active_pids.push_back(p.pid);
    }
    for (const auto& p : procs)
        io_reader_.update_prev(p.pid, p.read_bytes, p.write_bytes);
    io_reader_.purge(active_pids);

    last_snap_ = stats_reader_.read();
    last_snap_.total_procs    = static_cast<int>(procs.size());
    last_snap_.running_procs  = static_cast<int>(std::count_if(procs.begin(), procs.end(),
        [](const Process& p) { return p.state == ProcessState::Running; }));
    last_snap_.sleeping_procs = static_cast<int>(std::count_if(procs.begin(), procs.end(),
        [](const Process& p) { return p.state == ProcessState::Sleeping; }));

    const auto& limits_map = config_.app().limits;
    for (auto& p : procs) {
        auto it = limits_map.find(p.name);
        if (it != limits_map.end()) {
            p.cpu_limit_percent = it->second.cpu_limit_percent;
            p.mem_warn_mb       = it->second.mem_warn_mb;
        }
    }

    throttler_.update(procs, config_.app().refresh_rate_sec);

    process_list_.set_filter(search_bar_.query());
    process_list_.update(std::move(procs));
}

void TUI::render() {
    if (detail_view_.visible()) {
        detail_view_.draw(term_rows_, term_cols_);
        return;
    }

    header_height_ = header_.draw(term_cols_, last_snap_);

    attron(A_REVERSE);
    move(header_height_, 0);
    for (int i = 0; i < term_cols_; ++i) addch(' ');
    attroff(A_REVERSE);

    int list_start = header_height_ + 1;
    int list_rows  = std::max(2, term_rows_ - list_start - 1);

    process_list_.draw(list_start, list_rows, term_cols_);

    int bar_row = term_rows_ - 1;
    if (action_bar_.active()) {
        action_bar_.draw(bar_row, term_cols_);
    } else if (search_bar_.active()) {
        search_bar_.draw(bar_row, term_cols_);
    } else {
        attron(A_REVERSE);
        move(bar_row, 0);
        clrtoeol();
        mvaddnstr(bar_row, 0,
            "  q:Quit  Enter:Detail  /:Search  s:Sort  S:Rev  V:Tree  T:Theme"
            "  k:Kill  K:Force  p:Pause  r:Resume  n:Renice  a:Affinity"
            "  l:CpuLim  m:MemWarn",
            term_cols_);
        attroff(A_REVERSE);
    }

    refresh();
}

void TUI::confirm_signal(pid_t pid, const std::string& nm,
                          const std::string& verb, int sig) {
    action_bar_.begin_confirm(
        verb + " " + nm + " (PID " + std::to_string(pid) + ")?",
        [this, pid, sig]() {
            auto r = ProcessManager::send_signal(pid, sig);
            action_bar_.show_feedback(r.ok, r.message);
        });
}

void TUI::prompt_proc_limit(const std::string& nm, const char* label, const char* unit,
                             std::optional<double> ProcessLimitConfig::* field) {
    std::string hint;
    auto it = config_.app().limits.find(nm);
    if (it != config_.app().limits.end() && (it->second.*field).has_value())
        hint = " [now " + std::to_string(static_cast<int>(*(it->second.*field))) + unit + "]";

    action_bar_.begin_input(
        std::string(label) + " for " + nm + hint + " (0=off): ",
        [this, nm, label, unit, field](const std::string& s) {
            double val;
            try { val = std::stod(s); }
            catch (...) {
                action_bar_.show_feedback(false, "Invalid number: " + s);
                return;
            }
            auto& lim = config_.app().limits[nm];
            if (val <= 0.0) {
                (lim.*field).reset();
                if (!lim.cpu_limit_percent.has_value() && !lim.mem_warn_mb.has_value())
                    config_.app().limits.erase(nm);
                try { config_.save(); } catch (...) {}
                action_bar_.show_feedback(true, std::string(label) + " cleared for " + nm);
            } else {
                (lim.*field) = val;
                try { config_.save(); }
                catch (const std::exception& e) {
                    action_bar_.show_feedback(false, std::string("Save failed: ") + e.what());
                    return;
                }
                action_bar_.show_feedback(true,
                    std::string(label) + " " + std::to_string(static_cast<int>(val))
                    + unit + " set for " + nm);
            }
        });
}

void TUI::handle_input(int ch) {
    if (detail_view_.visible()) {
        if (detail_view_.handle_key(ch)) return;
    }

    if (action_bar_.active()) {
        action_bar_.handle_key(ch);
        return;
    }

    if (search_bar_.active()) {
        if (search_bar_.handle_key(ch)) {
            process_list_.set_filter(search_bar_.query());
            return;
        }
        // arrow keys and Enter fall through to navigation
    }

    int list_rows = std::max(2, term_rows_ - header_height_ - 2);
    int page_size = std::max(1, list_rows - 1);

    switch (ch) {
        case 'q': case 'Q':
            running_ = false;
            break;

        case KEY_UP:             process_list_.move_up();            break;
        case KEY_DOWN: case 'j': process_list_.move_down();          break;
        case KEY_PPAGE:          process_list_.page_up(page_size);   break;
        case KEY_NPAGE:          process_list_.page_down(page_size); break;
        case KEY_HOME:           process_list_.page_up(process_list_.display_size());   break;
        case KEY_END:            process_list_.page_down(process_list_.display_size()); break;

        case '\n': case '\r': case KEY_ENTER: {
            const Process* sel = process_list_.selected_process();
            if (sel) {
                auto children = process_list_.children_of_selected();
                ProcessDetail detail = DetailReader::read(sel->pid, *sel);
                detail.children = children;
                detail_view_.open(detail, children);
            }
            break;
        }

        case '/':
            search_bar_.activate();
            break;

        case 27:
            if (search_bar_.active()) {
                search_bar_.deactivate();
                process_list_.set_filter("");
            }
            break;

        case 's': process_list_.cycle_sort();      break;
        case 'S': process_list_.toggle_sort_dir(); break;
        case 'V': process_list_.toggle_tree();     break;

        case 'k': {
            const Process* sel = process_list_.selected_process();
            if (sel) confirm_signal(sel->pid, sel->name, "Kill", SIGTERM);
            break;
        }
        case 'K': {
            const Process* sel = process_list_.selected_process();
            if (sel) confirm_signal(sel->pid, sel->name, "Force-kill", SIGKILL);
            break;
        }
        case 'p': {
            const Process* sel = process_list_.selected_process();
            if (sel) confirm_signal(sel->pid, sel->name, "Pause (SIGSTOP)", SIGSTOP);
            break;
        }

        case 'r': {
            const Process* sel = process_list_.selected_process();
            if (sel) {
                auto r = ProcessManager::send_signal(sel->pid, SIGCONT);
                action_bar_.show_feedback(r.ok, r.message);
            }
            break;
        }

        case 'n': {
            const Process* sel = process_list_.selected_process();
            if (sel) {
                pid_t pid = sel->pid; std::string nm = sel->name;
                action_bar_.begin_input(
                    "Nice for " + nm + " (-20..19): ",
                    [this, pid](const std::string& s) {
                        int val;
                        try { val = std::stoi(s); }
                        catch (...) {
                            action_bar_.show_feedback(false, "Invalid number: " + s);
                            return;
                        }
                        auto r = ProcessManager::renice(pid, val);
                        action_bar_.show_feedback(r.ok, r.message);
                    });
            }
            break;
        }

        case 'a': {
            const Process* sel = process_list_.selected_process();
            if (sel) {
                pid_t pid = sel->pid; std::string nm = sel->name;
                action_bar_.begin_input(
                    "Affinity for " + nm + " (e.g. 0,1 or 0-3): ",
                    [this, pid](const std::string& s) {
                        uint64_t mask = 0;
                        if (!ProcessManager::parse_cpu_list(s, mask)) {
                            action_bar_.show_feedback(false, "Invalid CPU list: " + s);
                            return;
                        }
                        auto r = ProcessManager::set_affinity(pid, mask);
                        action_bar_.show_feedback(r.ok, r.message);
                    });
            }
            break;
        }

        case 'l': {
            const Process* sel = process_list_.selected_process();
            if (sel)
                prompt_proc_limit(sel->name, "CPU% cap", "%",
                                  &ProcessLimitConfig::cpu_limit_percent);
            break;
        }

        case 'm': {
            const Process* sel = process_list_.selected_process();
            if (sel)
                prompt_proc_limit(sel->name, "Mem warn", " MB",
                                  &ProcessLimitConfig::mem_warn_mb);
            break;
        }

        case 'T':
            Theme::apply(Theme::current() == ThemeType::Dark
                         ? ThemeType::Light : ThemeType::Dark);
            clear();
            break;

        case KEY_MOUSE: {
            MEVENT ev;
            if (getmouse(&ev) == OK) {
                if (ev.bstate & BUTTON4_PRESSED) {
                    for (int i = 0; i < 3; ++i) process_list_.move_up();
                } else if (ev.bstate & BUTTON5_PRESSED) {
                    for (int i = 0; i < 3; ++i) process_list_.move_down();
                } else if (ev.bstate & BUTTON1_CLICKED) {
                    int list_start = header_height_ + 1;
                    process_list_.handle_click(ev.y, ev.x, list_start);
                }
            }
            break;
        }

        case KEY_RESIZE:
            endwin();
            refresh();
            clear();
            getmaxyx(stdscr, term_rows_, term_cols_);
            header_height_ = Header::calc_height(proc_reader_.num_cpus(), term_cols_);
            break;

        default:
            break;
    }
}

}  // namespace processmanager
