#pragma once

#include <string>
#include <ncurses.h>

namespace processmanager {

// inline search/filter bar; header-only
class SearchBar {
public:
    bool              active() const { return active_; }
    const std::string& query() const { return query_; }

    void activate() { active_ = true; }

    void deactivate() {
        active_ = false;
        query_.clear();
    }

    // returns true if key consumed; arrow keys and Enter bubble up
    bool handle_key(int ch) {
        if (!active_) return false;

        if (ch == 27) {               // Esc, clear and close
            deactivate();
            return true;
        }
        if (ch == KEY_BACKSPACE || ch == 127 || ch == '\b') {
            if (!query_.empty()) query_.pop_back();
            return true;
        }
        // let navigation keys pass through
        if (ch == KEY_UP || ch == KEY_DOWN ||
            ch == KEY_PPAGE || ch == KEY_NPAGE || ch == '\n' || ch == '\r')
            return false;

        if (ch >= 32 && ch < 127) {   // printable ASCII
            query_ += static_cast<char>(ch);
            return true;
        }
        return true;  // consume unknowns while active
    }

    // draw search prompt with cursor
    void draw(int row, int /*cols*/) const {
        move(row, 0);
        clrtoeol();
        if (active_) {
            attron(A_BOLD);
            mvaddstr(row, 0, "/");
            attroff(A_BOLD);
            mvaddstr(row, 1, query_.c_str());
            // blinking block cursor
            attron(A_REVERSE);
            mvaddch(row, 1 + static_cast<int>(query_.size()), ' ');
            attroff(A_REVERSE);
        }
    }

private:
    bool        active_{false};
    std::string query_;
};

}  // namespace processmanager
