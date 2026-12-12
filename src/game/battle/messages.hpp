#pragma once
#include <deque>
#include <string_view>
namespace tm3 {
// Single-player queue in timer_reset.c. Each row gets two seconds at the front.
class Messages {
    std::deque<std::string_view> rows;
    int ticks = 0;
    static constexpr int duration = 120;

  public:
    void push(std::string_view message) {
        if (rows.size() == 3) {
            rows.pop_front();
            ticks = duration;
        } else if (rows.empty())
            ticks = duration;
        rows.push_back(message);
    }
    void step() {
        if (!rows.empty() && --ticks == 0) {
            rows.pop_front();
            ticks = duration;
        }
    }
    const auto& lines() const { return rows; }
};
} // namespace tm3
