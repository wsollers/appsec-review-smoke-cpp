#pragma once

#include <cstddef>
#include <map>
#include <string>

namespace studio_udp {

constexpr size_t kMaxVoters = 64;

class Ballot {
public:
    bool open(const std::string& topic) {
        if (phase_ != Phase::kIdle) {
            return false;
        }
        topic_ = topic;
        roll_.clear();
        voters_ = 0;
        approvals_ = 0;
        phase_ = Phase::kOpen;
        return true;
    }

    bool cast(const std::string& voter, bool approve) {
        if (phase_ != Phase::kOpen) {
            return false;
        }
        const auto it = roll_.find(voter);
        if (it == roll_.end()) {
            if (roll_.size() >= kMaxVoters) {
                return false;
            }
            ++voters_;
        } else if (it->second) {
            --approvals_;
        }
        roll_[voter] = approve;
        approvals_ += approve ? 1 : 0;
        return true;
    }

    bool withdraw(const std::string& voter) {
        const auto it = roll_.find(voter);
        if (phase_ == Phase::kIdle || it == roll_.end()) {
            return false;
        }
        approvals_ -= it->second ? 1 : 0;
        roll_.erase(it);
        if (--voters_ == 0) {
            phase_ = Phase::kIdle;
        }
        return true;
    }

    bool close() {
        if (phase_ != Phase::kOpen || voters_ == 0) {
            return false;
        }
        phase_ = Phase::kClosed;
        return true;
    }

    bool reopen() {
        if (phase_ != Phase::kClosed) {
            return false;
        }
        phase_ = Phase::kOpen;
        return true;
    }

    bool finish(bool& passed) {
        if (phase_ != Phase::kClosed) {
            return false;
        }
        passed = approval_percent() >= 60;
        phase_ = Phase::kIdle;
        return true;
    }

    int approval_percent() const { return approvals_ * 100 / voters_; }

    const std::string& topic() const { return topic_; }
    int voters() const { return voters_; }
    int approvals() const { return approvals_; }
    const char* phase_name() const {
        return phase_ == Phase::kOpen ? "open" : phase_ == Phase::kClosed ? "closed" : "idle";
    }

private:
    enum class Phase { kIdle, kOpen, kClosed };

    Phase phase_ = Phase::kIdle;
    std::string topic_;
    std::map<std::string, bool> roll_;
    int voters_ = 0;
    int approvals_ = 0;
};

}  // namespace studio_udp
