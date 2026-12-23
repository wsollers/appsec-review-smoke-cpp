#include "telemetry_digest.hpp"
#include "json_fields.hpp"
#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using camera::json;
using camera::Problem;

namespace {

constexpr int kFrameBoundsMs[] = {4, 8, 12, 16, 20, 25, 33, 50, 66, 100, 250, 1000};
constexpr size_t kFrameBounds = sizeof(kFrameBoundsMs) / sizeof(kFrameBoundsMs[0]);
constexpr int kTicksPerSecond = 32768;
constexpr int kMaxMarkSeconds = 65535;
constexpr int kMaxMarkMicros = 999999;
constexpr int kMaxSparklineColumns = 128;
constexpr size_t kMaxCaptures = 32;

struct FrameHistogram {
    size_t counts[kFrameBounds + 1] = {};
    size_t total = 0;
};

size_t bucket_for(int frame_ms) {
    size_t bucket = 0;
    while (bucket < kFrameBounds && frame_ms >= kFrameBoundsMs[bucket]) ++bucket;
    return bucket;
}

FrameHistogram count_frames(const std::vector<int>& frames) {
    FrameHistogram histogram;
    for (const int frame_ms : frames) {
        ++histogram.counts[bucket_for(frame_ms)];
        ++histogram.total;
    }
    return histogram;
}

int bucket_upper(size_t bucket) {
    return kFrameBoundsMs[bucket];
}

int frame_percentile(const FrameHistogram& histogram, size_t percent) {
    if (histogram.total == 0) return 0;
    const size_t rank = (histogram.total * percent + 99) / 100;
    size_t bucket = 0;
    size_t seen = histogram.counts[0];
    while (seen < rank) seen += histogram.counts[++bucket];
    return bucket_upper(bucket);
}

int tick_fraction(int micros) {
    return static_cast<int>(static_cast<int64_t>(micros) * kTicksPerSecond / 1000000);
}

int mark_ticks(int seconds, int micros) {
    return seconds * kTicksPerSecond + tick_fraction(micros);
}

size_t source_index(size_t column, size_t columns, size_t count) {
    return (column * count + count / 2) / columns;
}

std::vector<int> sparkline(const std::vector<int>& frames, size_t columns) {
    std::vector<int> out;
    out.reserve(columns);
    for (size_t column = 0; column < columns; ++column) {
        out.push_back(frames[source_index(column, columns, frames.size())]);
    }
    return out;
}

struct Capture {
    std::string label;
    std::vector<std::string> notes;
    int64_t sum = 0;
    int64_t samples = 0;
};

class CaptureLog {
public:
    bool begin(const std::string& label) {
        if (recording_ || captures_.size() >= kMaxCaptures) return false;
        captures_.push_back(std::make_unique<Capture>());
        latest_ = captures_.back().get();
        latest_->label = label;
        recording_ = true;
        return true;
    }

    bool add(int value) {
        if (!recording_) return false;
        latest_->sum += value;
        ++latest_->samples;
        return true;
    }

    bool finish() {
        if (!recording_) return false;
        recording_ = false;
        return true;
    }

    bool annotate(const std::string& text) {
        if (latest_ == nullptr) return false;
        latest_->notes.push_back(text);
        return true;
    }

    bool purge(size_t keep) {
        const size_t kept = std::max<size_t>(keep, 1);
        if (captures_.size() <= kept) return false;
        captures_.erase(captures_.begin(), captures_.end() - static_cast<std::ptrdiff_t>(kept));
        return true;
    }

    json summary() const {
        json out = json::array();
        for (const auto& capture : captures_) {
            out.push_back(json{
                {"label", capture->label},
                {"samples", capture->samples},
                {"mean", capture->samples > 0 ? capture->sum / capture->samples : 0},
                {"notes", capture->notes},
            });
        }
        return out;
    }

private:
    std::vector<std::unique_ptr<Capture>> captures_;
    Capture* latest_ = nullptr;
    bool recording_ = false;
};

std::vector<int> read_frames(const json& body) {
    std::vector<int> frames;
    const size_t count = camera::list_length(body, "frames");
    if (count > camera::kMaxFrames) throw Problem(413, "too many telemetry frames");
    if (count == 0) return frames;
    frames.reserve(count);
    const json& list = body.at("frames");
    for (size_t i = 0; i < count; ++i) {
        frames.push_back(camera::clamped_item(list[i], 0, camera::kMaxFrameMs));
    }
    return frames;
}

json place_marks(const json& marks) {
    std::vector<std::pair<int, std::string>> placed;
    for (size_t i = 0; i < marks.size(); ++i) {
        const int seconds = camera::clamped_field(marks[i], "s", 0, 0, kMaxMarkSeconds);
        const int micros = camera::clamped_field(marks[i], "us", 0, 0, kMaxMarkMicros);
        placed.emplace_back(mark_ticks(seconds, micros), camera::text_field(marks[i], "name", "mark"));
    }
    std::stable_sort(placed.begin(), placed.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    json out = json::array();
    int previous = 0;
    for (const auto& mark : placed) {
        out.push_back(json{{"name", mark.second}, {"ticks", mark.first}, {"gap", mark.first - previous}});
        previous = mark.first;
    }
    return out;
}

json replay_captures(const json& ops) {
    CaptureLog log;
    size_t refused = 0;
    for (size_t i = 0; i < ops.size(); ++i) {
        const json& entry = ops[i];
        const std::string op = camera::text_field(entry, "op", "add");
        bool done = false;
        if (op == "begin") done = log.begin(camera::text_field(entry, "label", "capture"));
        else if (op == "add") done = log.add(camera::clamped_field(entry, "value", 0, 0, camera::kMaxFrameMs));
        else if (op == "finish") done = log.finish();
        else if (op == "note") done = log.annotate(camera::text_field(entry, "text", ""));
        else if (op == "purge") done = log.purge(static_cast<size_t>(camera::clamped_field(entry, "keep", 1, 0, 64)));
        if (!done) ++refused;
    }
    return json{{"list", log.summary()}, {"refused", refused}};
}

} // namespace

namespace camera {

json digest_telemetry(const json& body) {
    const std::vector<int> frames = read_frames(body);
    if (list_length(body, "marks") > kMaxMarks || list_length(body, "captures") > kMaxCaptureOps) {
        throw Problem(413, "telemetry batch exceeds its limits");
    }

    const FrameHistogram histogram = count_frames(frames);
    json out{
        {"frames", frames.size()},
        {"p50_ms", frame_percentile(histogram, 50)},
        {"p95_ms", frame_percentile(histogram, 95)},
        {"p99_ms", frame_percentile(histogram, 99)},
    };
    if (!frames.empty()) {
        const int columns = clamped_field(body, "columns", 32, 1, kMaxSparklineColumns);
        out["sparkline"] = sparkline(frames, static_cast<size_t>(columns));
    }
    if (list_length(body, "marks") > 0) out["marks"] = place_marks(body.at("marks"));
    if (list_length(body, "captures") > 0) out["captures"] = replay_captures(body.at("captures"));
    return out;
}

} // namespace camera
