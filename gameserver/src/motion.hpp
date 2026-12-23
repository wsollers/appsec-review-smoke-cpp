#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdlib>

namespace studio_udp {

constexpr int64_t kMaxSpeedCms = 10000;
constexpr int64_t kMaxLeadMs = 1500;

class LeadEstimator {
public:
    void set_speed(int64_t speed_cms) {
        speed_cms_ = static_cast<int>(std::min(std::max(speed_cms, -kMaxSpeedCms), kMaxSpeedCms));
    }

    void set_window(int64_t window_ms) {
        window_ms_ = static_cast<int>(std::min(std::max<int64_t>(window_ms, 0), kMaxLeadMs));
    }

    void set_unit_scale(int units_per_cm) { units_per_cm_ = units_per_cm; }

    int lead_units() const {
        return speed_cms_ * window_ms_ * units_per_cm_ / 1000;
    }

    int64_t aim_at(int64_t position_units) const {
        return position_units + lead_units();
    }

    int speed_cms() const { return speed_cms_; }
    int window_ms() const { return window_ms_; }

private:
    int speed_cms_ = 0;
    int window_ms_ = 250;
    int units_per_cm_ = 16;
};

constexpr int kInitialRttUs = 100000;
constexpr int64_t kMaxRttUs = 300000000;

class RttFilter {
public:
    void fold(int rtt_us) {
        const int drift = rtt_us - smoothed_us();
        scaled_rtt_ += drift;
        scaled_dev_ += std::abs(drift) - scaled_dev_ / 4;
    }

    int smoothed_us() const { return scaled_rtt_ / 8; }
    int deviation_us() const { return scaled_dev_ / 4; }

private:
    int scaled_rtt_ = kInitialRttUs * 8;
    int scaled_dev_ = 0;
};

class LinkStats {
public:
    bool report(int64_t rtt_us, int64_t lost) {
        if (rtt_us <= 0 || rtt_us > kMaxRttUs || lost < 0 || lost > 1000) {
            return false;
        }
        rtt_.fold(static_cast<int>(rtt_us));
        lost_ += static_cast<uint64_t>(lost);
        ++reports_;
        return true;
    }

    int64_t retry_after_us() const {
        return static_cast<int64_t>(rtt_.smoothed_us()) + 4 * static_cast<int64_t>(rtt_.deviation_us());
    }

    const RttFilter& rtt() const { return rtt_; }
    uint64_t lost() const { return lost_; }
    uint64_t reports() const { return reports_; }

private:
    RttFilter rtt_;
    uint64_t lost_ = 0;
    uint64_t reports_ = 0;
};

}  // namespace studio_udp
