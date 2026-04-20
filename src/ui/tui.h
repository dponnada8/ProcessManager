#pragma once

#include <chrono>
#include <csignal>
#include <optional>
#include <string>
#include "config/config.h"
#include "proc/io_reader.h"
#include "proc/proc_reader.h"
#include "proc/system_stats.h"
#include "proc/process_manager.h"
#include "proc/throttler.h"
#include "ui/action_bar.h"
#include "ui/detail_view.h"
#include "ui/header.h"
#include "ui/process_list.h"
#include "ui/search_bar.h"

namespace processmanager {

// cli overrides for config values
struct StartupArgs {
    std::optional<std::string> sort;     // e.g. "mem", "pid"
    std::optional<double>      refresh;  // seconds
    std::optional<std::string> theme;    // "dark" or "light"
};

class TUI {
public:
    explicit TUI(const StartupArgs& args = {});
    ~TUI();

    void run();

private:
    void init_ncurses();
    void cleanup_ncurses();
    void update_data();
    void render();
    void handle_input(int ch);
    void confirm_signal(pid_t pid, const std::string& nm, const std::string& verb, int sig);
    void prompt_proc_limit(const std::string& nm, const char* label, const char* unit,
                           std::optional<double> ProcessLimitConfig::* field);

    // data sources
    Config            config_;
    ProcReader        proc_reader_;
    IOReader          io_reader_;
    SystemStatsReader stats_reader_;
    SystemSnapshot    last_snap_;

    // widgets
    Header       header_;
    ProcessList  process_list_;
    SearchBar    search_bar_;
    DetailView   detail_view_;
    ActionBar    action_bar_;
    Throttler    throttler_;

    // state
    bool running_{true};
    int  term_rows_{24};
    int  term_cols_{80};
    int  header_height_{3};

    std::chrono::steady_clock::time_point last_update_;
    bool first_update_{true};

    // signal handling
    static volatile sig_atomic_t quit_flag_;
    static void on_signal(int sig);
};

}  // namespace processmanager
