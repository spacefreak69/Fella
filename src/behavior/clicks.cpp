#include "clicks.h"

#include <algorithm>

namespace fella {
namespace {

double steadySeconds() {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

}  // namespace

ClickCounter::ClickCounter(int threshold, double windowS, Clock clock)
    : threshold_(std::max(1, threshold)),
      windowS_(std::max(0.0, windowS)),
      clock_(clock ? std::move(clock) : Clock(steadySeconds)) {}

void ClickCounter::configure(int threshold, double windowS) {
    threshold_ = std::max(1, threshold);
    windowS_ = std::max(0.0, windowS);
}

bool ClickCounter::registerClick() {
    const double now = clock_();
    const double cutoff = now - windowS_;
    while (!clicks_.empty() && clicks_.front() <= cutoff) {
        clicks_.pop_front();
    }
    clicks_.push_back(now);
    if (static_cast<int>(clicks_.size()) >= threshold_) {
        clicks_.clear();
        return true;
    }
    return false;
}

void ClickCounter::reset() {
    clicks_.clear();
}

}  // namespace fella
