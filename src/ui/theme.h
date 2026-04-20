#pragma once

#include <ncurses.h>

namespace processmanager {

// ncurses color pair IDs
namespace cp {
    constexpr int Default    = 0;
    constexpr int CpuLow     = 1;   // green, CPU/mem < 50%
    constexpr int CpuMed     = 2;   // yellow, CPU/mem 50-80%
    constexpr int CpuHigh    = 3;   // red, CPU/mem > 80%
    constexpr int MemBar     = 4;   // cyan, memory bar fill
    constexpr int SwapBar    = 5;   // magenta, swap bar fill
    constexpr int Selected   = 6;   // white on blue, selected row
    constexpr int HeaderLbl  = 7;   // bold cyan, bar labels (CPU/Mem/Swp)
    constexpr int ColHeader  = 8;   // bold white, column header row
    constexpr int ProcessNew = 9;   // bold, newly appeared process
    constexpr int Zombie     = 10;  // red, zombie process
    constexpr int Stopped    = 11;  // yellow, stopped process
    constexpr int Running    = 12;  // green, running (R state)
}

enum class ThemeType { Dark, Light };

class Theme {
public:
    // init colors after initscr()
    static void init(ThemeType t = ThemeType::Dark);

    // switch theme at runtime
    static void apply(ThemeType t);

    static ThemeType current() { return current_; }

private:
    static ThemeType current_;
};

}  // namespace processmanager
