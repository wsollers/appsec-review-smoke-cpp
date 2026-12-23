#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace studio_udp {

constexpr size_t kMinRailKeys = 2;
constexpr size_t kMaxRailKeys = 64;

struct RailKey {
    int64_t time_ms = 0;
    int64_t x = 0;
    int64_t y = 0;
    int64_t z = 0;
};

struct RailTrack {
    std::vector<RailKey> keys;

    int64_t start_ms() const { return keys.front().time_ms; }
    int64_t end_ms() const { return keys.back().time_ms; }
};

inline RailTrack order_rail_keys(std::vector<RailKey> keys) {
    std::stable_sort(keys.begin(), keys.end(), [](const RailKey& a, const RailKey& b) {
        return a.time_ms < b.time_ms;
    });
    const auto last = std::unique(keys.begin(), keys.end(), [](const RailKey& a, const RailKey& b) {
        return a.time_ms == b.time_ms;
    });
    return RailTrack{std::vector<RailKey>(keys.begin(), last)};
}

inline bool build_rail_track(const std::vector<RailKey>& keys, RailTrack& track) {
    if (keys.size() < kMinRailKeys || keys.size() > kMaxRailKeys) {
        return false;
    }
    track = order_rail_keys(keys);
    return true;
}

inline size_t rail_segment_at(const RailTrack& track, int64_t at_ms) {
    size_t segment = 0;
    while (segment < track.keys.size() - 2 && track.keys[segment + 1].time_ms <= at_ms) {
        ++segment;
    }
    return segment;
}

inline int64_t rail_blend(int64_t from, int64_t to, int64_t into_ms, int64_t span_ms) {
    return from + (to - from) * into_ms / span_ms;
}

inline RailKey rail_position(const RailTrack& track, int64_t at_ms) {
    const int64_t at = std::min(std::max(at_ms, track.start_ms()), track.end_ms());
    const size_t segment = rail_segment_at(track, at);
    const RailKey& from = track.keys[segment];
    const RailKey& to = track.keys[segment + 1];
    const int64_t span = to.time_ms - from.time_ms;
    const int64_t into = at - from.time_ms;

    RailKey out;
    out.time_ms = at;
    out.x = rail_blend(from.x, to.x, into, span);
    out.y = rail_blend(from.y, to.y, into, span);
    out.z = rail_blend(from.z, to.z, into, span);
    return out;
}

class RailPlayer {
public:
    void load(RailTrack track) {
        stop();
        track_ = std::make_unique<RailTrack>(std::move(track));
    }

    bool play() {
        if (!track_) {
            return false;
        }
        held_ = false;
        playing_ = true;
        position_ms_ = track_->start_ms();
        return true;
    }

    bool hold() {
        if (!playing_) {
            return false;
        }
        playing_ = false;
        held_ = true;
        return true;
    }

    bool resume() {
        if (!held_) {
            return false;
        }
        held_ = false;
        playing_ = true;
        return true;
    }

    void stop() {
        playing_ = false;
        position_ms_ = 0;
    }

    void clear() {
        stop();
        track_.reset();
    }

    bool advance(int64_t step_ms) {
        if (!playing_) {
            return false;
        }
        position_ms_ += step_ms;
        if (position_ms_ >= track_->end_ms()) {
            position_ms_ = track_->end_ms();
            playing_ = false;
        }
        return true;
    }

    bool sample(int64_t at_ms, RailKey& out) const {
        if (!track_) {
            return false;
        }
        out = rail_position(*track_, at_ms);
        return true;
    }

    bool playing() const { return playing_; }
    int64_t position_ms() const { return position_ms_; }
    size_t key_count() const { return track_ ? track_->keys.size() : 0; }

private:
    std::unique_ptr<RailTrack> track_;
    int64_t position_ms_ = 0;
    bool playing_ = false;
    bool held_ = false;
};

}  // namespace studio_udp
