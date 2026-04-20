#include "action_bar.h"

#include <cctype>
#include <cstdio>
#include <ncurses.h>
#include "ui/theme.h"

namespace processmanager {

void ActionBar::begin_confirm(const std::string& prompt,
                               std::function<void()> on_confirm) {
    state_      = State::Confirm;
    prompt_     = prompt;
    input_.clear();
    on_confirm_ = std::move(on_confirm);
    on_submit_  = nullptr;
}

void ActionBar::begin_input(const std::string& prompt,
                             std::function<void(const std::string&)> on_submit) {
    state_      = State::Input;
    prompt_     = prompt;
    input_.clear();
    on_submit_  = std::move(on_submit);
    on_confirm_ = nullptr;
}

void ActionBar::show_feedback(bool ok, const std::string& msg) {
    state_         = State::Feedback;
    feedback_ok_   = ok;
    prompt_        = msg;
    feedback_time_ = std::chrono::steady_clock::now();
}

void ActionBar::dismiss() {
    state_ = State::Idle;
    prompt_.clear();
    input_.clear();
    on_confirm_ = nullptr;
    on_submit_  = nullptr;
}

bool ActionBar::handle_key(int ch) {
    switch (state_) {
        case State::Idle:
            return false;

        case State::Confirm:
            if (ch == 'y' || ch == 'Y') {
                if (on_confirm_) on_confirm_();
                // only dismiss if on_confirm didn't set feedback
                if (state_ == State::Confirm) dismiss();
            } else {
                dismiss();
            }
            return true;

        case State::Input:
            if (ch == 27) {                              // Esc, cancel
                dismiss();
            } else if (ch == '\n' || ch == '\r' || ch == KEY_ENTER) {
                if (on_submit_) on_submit_(input_);
                if (state_ == State::Input) dismiss();
            } else if (ch == KEY_BACKSPACE || ch == 127 || ch == '\b') {
                if (!input_.empty()) input_.pop_back();
            } else if (std::isprint(ch) && input_.size() < 48) {
                input_ += static_cast<char>(ch);
            }
            return true;

        case State::Feedback:
            dismiss();
            return true;
    }
    return false;
}

void ActionBar::draw(int row, int term_cols) const {
    if (state_ == State::Feedback) {
        double elapsed = std::chrono::duration<double>(
            std::chrono::steady_clock::now() - feedback_time_).count();
        if (elapsed > 3.0) {
            const_cast<ActionBar*>(this)->dismiss();
            return;
        }
    }

    move(row, 0);
    clrtoeol();

    switch (state_) {
        case State::Idle:
            break;

        case State::Confirm: {
            attron(A_REVERSE | A_BOLD);
            char buf[256];
            snprintf(buf, sizeof(buf), " %s  [y/N]", prompt_.c_str());
            mvaddnstr(row, 0, buf, term_cols);
            attroff(A_REVERSE | A_BOLD);
            break;
        }

        case State::Input: {
            attron(A_REVERSE);
            char buf[256];
            snprintf(buf, sizeof(buf), " %s%s_", prompt_.c_str(), input_.c_str());
            mvaddnstr(row, 0, buf, term_cols);
            attroff(A_REVERSE);
            break;
        }

        case State::Feedback: {
            int pair = feedback_ok_ ? cp::CpuLow : cp::CpuHigh;
            attron(COLOR_PAIR(pair) | A_BOLD);
            char buf[256];
            snprintf(buf, sizeof(buf), "  %s %s",
                     feedback_ok_ ? "OK:" : "ERR:", prompt_.c_str());
            mvaddnstr(row, 0, buf, term_cols);
            attroff(COLOR_PAIR(pair) | A_BOLD);
            break;
        }
    }
}

}  // namespace processmanager
