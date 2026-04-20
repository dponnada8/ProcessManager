#pragma once

#include <chrono>
#include <functional>
#include <string>

namespace processmanager {

// bottom-row bar for confirm/input/feedback interactions
class ActionBar {
public:
    enum class State { Idle, Confirm, Input, Feedback };

    bool  active() const { return state_ != State::Idle; }
    State state()  const { return state_; }

    // show yes/no confirm prompt
    void begin_confirm(const std::string& prompt, std::function<void()> on_confirm);

    // show text input prompt
    void begin_input(const std::string& prompt,
                     std::function<void(const std::string&)> on_submit);

    // show result message; auto-clears after 3s
    void show_feedback(bool ok, const std::string& msg);

    void dismiss();

    // returns true if key consumed
    bool handle_key(int ch);

    // render on given row
    void draw(int row, int term_cols) const;

private:
    State       state_  = State::Idle;
    std::string prompt_;
    std::string input_;
    bool        feedback_ok_{true};

    std::function<void()>                   on_confirm_;
    std::function<void(const std::string&)> on_submit_;

    std::chrono::steady_clock::time_point feedback_time_;
};

}  // namespace processmanager
