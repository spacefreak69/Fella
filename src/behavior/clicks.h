#pragma once

#include <chrono>
#include <deque>
#include <functional>

namespace fella {

class ClickCounter {
public:
    using Clock = std::function<double()>;

    explicit ClickCounter(int threshold = 5, double windowS = 2.0, Clock clock = {});

    void configure(int threshold, double windowS);
    bool registerClick();
    void reset();

    std::size_t count() const { return clicks_.size(); }
    int threshold() const { return threshold_; }

private:
    int threshold_;
    double windowS_;
    Clock clock_;
    std::deque<double> clicks_;
};

}  // namespace fella
