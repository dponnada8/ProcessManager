#pragma once

#include <string>
#include <vector>
#include <sys/types.h>
#include "proc/detail_reader.h"

namespace processmanager {

// full-screen process detail overlay
class DetailView {
public:
    // open panel for given process
    void open(const ProcessDetail& detail, const std::vector<pid_t>& children);

    // hide the panel
    void close();

    bool visible() const { return visible_; }

    // draw panel; only call when visible
    void draw(int term_rows, int term_cols) const;

    // returns true if key consumed
    bool handle_key(int ch);

private:
    // rebuild lines from detail data
    void render_lines(const ProcessDetail& detail,
                      const std::vector<pid_t>& children, int cols);

    void section(const std::string& title);
    void line(const std::string& text = "");
    void line_kv(const std::string& key, const std::string& val);

    std::vector<std::string> lines_;
    int  scroll_{0};
    bool visible_{false};

    // cached for re-render on resize
    ProcessDetail      last_detail_;
    std::vector<pid_t> last_children_;
    int                last_cols_{0};
};

}  // namespace processmanager
