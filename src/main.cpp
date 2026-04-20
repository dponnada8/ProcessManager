#include <cstdlib>
#include <exception>
#include <iostream>
#include <string>
#include "ui/tui.h"

#ifndef PROCESSMANAGER_VERSION
#  define PROCESSMANAGER_VERSION "dev"
#endif

static void print_version() {
    std::cout << "processmanager " PROCESSMANAGER_VERSION "\n";
}

static void print_help(const char* prog) {
    std::cout <<
        "Usage: " << prog << " [OPTIONS]\n"
        "\n"
        "A real-time Linux process manager.\n"
        "\n"
        "Options:\n"
        "  -h, --help             Show this help message and exit\n"
        "  -v, --version          Print version and exit\n"
        "  --sort <column>        Initial sort column\n"
        "                           cpu mem pid name user runtime pri read write\n"
        "                           (default: cpu)\n"
        "  --refresh <seconds>    Refresh interval in seconds (default: 1.0)\n"
        "  --theme <name>         Color theme: dark  light  (default: dark)\n"
        "\n"
        "Keybindings:\n"
        "  q            Quit\n"
        "  Up/Down      Navigate list        Mouse click   Select row\n"
        "  PgUp/PgDn    Page up / down       Mouse wheel   Scroll 3 rows\n"
        "  Enter        Open detail view     Click header  Sort by column\n"
        "  /            Search / filter\n"
        "  s            Cycle sort column    S  Toggle sort direction\n"
        "  V            Toggle tree view     T  Toggle dark / light theme\n"
        "  k            Kill selected (SIGTERM, confirm)   K  Force kill (SIGKILL)\n"
        "  p            Pause selected (SIGSTOP, confirm)  r  Resume (SIGCONT)\n"
        "  n            Renice selected process\n"
        "  a            Set CPU affinity (e.g. 0,1  0-3  0xff)\n"
        "  l            Set CPU%% throttle limit for process name (0 = off)\n"
        "  m            Set memory warning threshold in MB  (0 = off)\n"
        "\n"
        "Config file: ~/.processmanager/config.json\n";
}

static bool parse_args(int argc, char* argv[],
                       processmanager::StartupArgs& out) {
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];

        if (a == "-h" || a == "--help") {
            print_help(argv[0]);
            std::exit(EXIT_SUCCESS);
        }
        if (a == "-v" || a == "--version") {
            print_version();
            std::exit(EXIT_SUCCESS);
        }

        // options that require a value argument
        auto require_next = [&]() -> bool {
            if (i + 1 >= argc) {
                std::cerr << "processmanager: " << a << " requires an argument\n";
                return false;
            }
            return true;
        };

        if (a == "--sort") {
            if (!require_next()) return false;
            out.sort = argv[++i];
        } else if (a == "--refresh") {
            if (!require_next()) return false;
            try {
                double r = std::stod(argv[++i]);
                if (r <= 0.0) throw std::invalid_argument("must be > 0");
                out.refresh = r;
            } catch (...) {
                std::cerr << "processmanager: invalid refresh rate '"
                          << argv[i] << "'\n";
                return false;
            }
        } else if (a == "--theme") {
            if (!require_next()) return false;
            std::string t = argv[++i];
            if (t != "dark" && t != "light") {
                std::cerr << "processmanager: unknown theme '" << t
                          << "' (use: dark, light)\n";
                return false;
            }
            out.theme = t;
        } else {
            std::cerr << "processmanager: unknown option '" << a
                      << "'  (try --help)\n";
            return false;
        }
    }
    return true;
}

int main(int argc, char* argv[]) {
    processmanager::StartupArgs args;
    if (!parse_args(argc, argv, args))
        return EXIT_FAILURE;

    try {
        processmanager::TUI tui(args);
        tui.run();
    } catch (const std::exception& e) {
        // TUI destructor calls endwin() so stderr is safe here
        std::cerr << "processmanager: " << e.what() << '\n';
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
