#include "camera_path.hpp"
#include "json_fields.hpp"
#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

using camera::json;
using camera::Problem;

namespace {

constexpr int kMaxPathRange = 100000;
constexpr int kMaxDollyStep = 1048576;
constexpr int kMaxPreviewFrames = 120;
constexpr size_t kShareCodeText = 32;
constexpr int kShareGroup = 4;

struct PathTiming {
    int lead_frames = 0;
    int body_frames = 0;
};

int frames_for(int duration_ms, int fps) {
    return (duration_ms * fps + 999) / 1000;
}

bool plan_timing(int duration_ms, int lead_in_ms, int fps, PathTiming& timing) {
    if (lead_in_ms >= duration_ms) return false;
    timing.lead_frames = frames_for(lead_in_ms, fps);
    timing.body_frames = frames_for(duration_ms, fps) - timing.lead_frames;
    return true;
}

int ease_per_frame(const PathTiming& timing, int range) {
    return range / timing.body_frames;
}

std::vector<int> path_positions(const PathTiming& timing, int range) {
    const int step = ease_per_frame(timing, range);
    const int frames = std::min(timing.lead_frames + timing.body_frames, kMaxPreviewFrames);
    std::vector<int> out;
    out.reserve(static_cast<size_t>(frames));
    for (int frame = 0; frame < frames; ++frame) {
        out.push_back(std::max(frame - timing.lead_frames, 0) * step);
    }
    return out;
}

struct PathKey {
    int time_ms = 0;
    int value = 0;
};

class PathEditor {
public:
    void insert(const PathKey& key) {
        const auto at = std::upper_bound(keys_.begin(), keys_.end(), key, [](const PathKey& a, const PathKey& b) {
            return a.time_ms < b.time_ms;
        });
        const size_t position = static_cast<size_t>(at - keys_.begin());
        std::vector<PathKey> next;
        next.reserve(keys_.size() + 1);
        next.insert(next.end(), keys_.begin(), at);
        next.push_back(key);
        next.insert(next.end(), at, keys_.end());
        commit(std::move(next));
        cursor_ = position;
    }

    bool remove() {
        if (keys_.empty()) return false;
        std::vector<PathKey> next;
        next.reserve(keys_.size() - 1);
        for (size_t i = 0; i < keys_.size(); ++i) {
            if (i != cursor_) next.push_back(keys_[i]);
        }
        commit(std::move(next));
        cursor_ = keys_.empty() ? 0 : std::min(cursor_, keys_.size() - 1);
        return true;
    }

    bool select(size_t index) {
        if (index >= keys_.size()) return false;
        cursor_ = index;
        return true;
    }

    bool undo() {
        if (!can_undo_) return false;
        std::swap(keys_, previous_);
        return true;
    }

    bool selected(PathKey& out) const {
        if (keys_.empty()) return false;
        out = keys_[cursor_];
        return true;
    }

    const std::vector<PathKey>& keys() const { return keys_; }

private:
    void commit(std::vector<PathKey> next) {
        previous_ = std::move(keys_);
        keys_ = std::move(next);
        can_undo_ = true;
    }

    std::vector<PathKey> keys_;
    std::vector<PathKey> previous_;
    size_t cursor_ = 0;
    bool can_undo_ = false;
};

class DollyTrack {
public:
    void advance(int step) {
        offset_ += step;
        furthest_ = std::max(furthest_, offset_);
    }

    int offset() const { return offset_; }
    int furthest() const { return furthest_; }

private:
    int offset_ = 0;
    int furthest_ = 0;
};

struct ShareCode {
    size_t used = 0;
    char text[kShareCodeText];
    uint8_t seed_bytes = 0;
};

void put_char(ShareCode& code, char value) {
    code.text[code.used++] = value;
}

void put_symbol(ShareCode& code, uint32_t symbol, int position) {
    static constexpr char kSymbols[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    if (position > 0 && position % kShareGroup == 0) put_char(code, '-');
    put_char(code, kSymbols[symbol & 31U]);
}

bool encode_share(const std::vector<uint8_t>& seed, ShareCode& code) {
    if (seed.empty() || seed.size() > camera::kMaxSeedBytes) return false;
    code.used = 0;
    code.seed_bytes = static_cast<uint8_t>(seed.size());
    uint32_t pending = 0;
    int bits = 0;
    int position = 0;
    for (const uint8_t byte : seed) {
        pending = ((pending << 8) | byte) & 0xFFFFU;
        bits += 8;
        while (bits >= 5) {
            bits -= 5;
            put_symbol(code, pending >> bits, position++);
        }
    }
    if (bits > 0) put_symbol(code, pending << (5 - bits), position);
    put_char(code, '\0');
    return true;
}

int hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
    return -1;
}

std::vector<uint8_t> seed_from_hex(const std::string& text) {
    if (text.size() % 2 != 0) throw Problem(400, "invalid camera seed");
    std::vector<uint8_t> out;
    for (size_t i = 0; i < text.size(); i += 2) {
        const int high = hex_digit(text[i]);
        const int low = hex_digit(text[i + 1]);
        if (high < 0 || low < 0) throw Problem(400, "invalid camera seed");
        out.push_back(static_cast<uint8_t>(high * 16 + low));
    }
    return out;
}

json key_json(const PathKey& key) {
    return json{{"t", key.time_ms}, {"value", key.value}};
}

json edit_keys(const json& edits) {
    PathEditor editor;
    size_t refused = 0;
    for (size_t i = 0; i < edits.size(); ++i) {
        const json& edit = edits[i];
        const std::string op = camera::text_field(edit, "op", "insert");
        bool done = false;
        if (op == "insert") {
            PathKey key;
            key.time_ms = camera::clamped_field(edit, "t", 0, 0, camera::kMaxPathMs);
            key.value = camera::clamped_field(edit, "value", 0, -kMaxPathRange, kMaxPathRange);
            editor.insert(key);
            done = true;
        } else if (op == "remove") {
            done = editor.remove();
        } else if (op == "select") {
            done = editor.select(static_cast<size_t>(camera::clamped_field(edit, "index", 0, 0, kMaxPathRange)));
        } else if (op == "undo") {
            done = editor.undo();
        }
        if (!done) ++refused;
    }

    json keys = json::array();
    for (const auto& key : editor.keys()) keys.push_back(key_json(key));
    json out{{"keys", keys}, {"refused", refused}};
    PathKey current;
    if (editor.selected(current)) out["selected"] = key_json(current);
    return out;
}

json run_dolly(const json& steps) {
    DollyTrack track;
    for (size_t i = 0; i < steps.size(); ++i) {
        track.advance(camera::clamped_item(steps[i], -kMaxDollyStep, kMaxDollyStep));
    }
    return json{{"offset", track.offset()}, {"furthest", track.furthest()}};
}

} // namespace

namespace camera {

json preview_camera_path(const json& body) {
    const int fps = clamped_field(body, "fps", 30, 1, kMaxPathFps);
    PathTiming timing;
    if (!plan_timing(clamped_field(body, "duration_ms", 1000, 1, kMaxPathMs),
                     clamped_field(body, "lead_in_ms", 0, 0, kMaxPathMs), fps, timing)) {
        throw Problem(400, "camera lead-in exceeds the path");
    }
    if (list_length(body, "edits") > kMaxPathEdits || list_length(body, "dolly") > kMaxDollySteps) {
        throw Problem(413, "camera path exceeds its limits");
    }

    const int range = clamped_field(body, "range", 1000, -kMaxPathRange, kMaxPathRange);
    json out{
        {"fps", fps},
        {"lead_frames", timing.lead_frames},
        {"body_frames", timing.body_frames},
        {"positions", path_positions(timing, range)},
    };
    if (list_length(body, "edits") > 0) out["track"] = edit_keys(body.at("edits"));
    if (list_length(body, "dolly") > 0) out["dolly"] = run_dolly(body.at("dolly"));

    const std::string seed = text_field(body, "seed", "");
    if (!seed.empty()) {
        ShareCode code;
        if (!encode_share(seed_from_hex(seed), code)) throw Problem(400, "invalid camera seed");
        out["share_code"] = std::string(code.text);
        out["seed_bytes"] = static_cast<int>(code.seed_bytes);
    }
    return out;
}

} // namespace camera
