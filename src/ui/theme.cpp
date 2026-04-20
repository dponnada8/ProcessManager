#include "theme.h"

namespace processmanager {

ThemeType Theme::current_ = ThemeType::Dark;

void Theme::init(ThemeType t) {
    start_color();
    use_default_colors();  // allows color -1 = terminal default background
    apply(t);
}

void Theme::apply(ThemeType t) {
    current_ = t;

    if (t == ThemeType::Dark) {
        init_pair(cp::CpuLow,    COLOR_GREEN,   -1);
        init_pair(cp::CpuMed,    COLOR_YELLOW,  -1);
        init_pair(cp::CpuHigh,   COLOR_RED,     -1);
        init_pair(cp::MemBar,    COLOR_CYAN,    -1);
        init_pair(cp::SwapBar,   COLOR_MAGENTA, -1);
        init_pair(cp::Selected,  COLOR_BLACK,   COLOR_CYAN);
        init_pair(cp::HeaderLbl, COLOR_CYAN,    -1);
        init_pair(cp::ColHeader, COLOR_BLACK,   COLOR_WHITE);
        init_pair(cp::ProcessNew,COLOR_WHITE,   -1);
        init_pair(cp::Zombie,    COLOR_RED,     -1);
        init_pair(cp::Stopped,   COLOR_YELLOW,  -1);
        init_pair(cp::Running,   COLOR_GREEN,   -1);
    } else {
        // Light theme
        init_pair(cp::CpuLow,    COLOR_GREEN,   -1);
        init_pair(cp::CpuMed,    COLOR_YELLOW,  -1);
        init_pair(cp::CpuHigh,   COLOR_RED,     -1);
        init_pair(cp::MemBar,    COLOR_BLUE,    -1);
        init_pair(cp::SwapBar,   COLOR_MAGENTA, -1);
        init_pair(cp::Selected,  COLOR_WHITE,   COLOR_BLUE);
        init_pair(cp::HeaderLbl, COLOR_BLUE,    -1);
        init_pair(cp::ColHeader, COLOR_WHITE,   COLOR_BLUE);
        init_pair(cp::ProcessNew,COLOR_BLACK,   -1);
        init_pair(cp::Zombie,    COLOR_RED,     -1);
        init_pair(cp::Stopped,   COLOR_YELLOW,  -1);
        init_pair(cp::Running,   COLOR_GREEN,   -1);
    }
}

}  // namespace processmanager
