#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace studio_udp {

constexpr uint8_t kSnapshotFormat = 2;
constexpr size_t kMaxSnapshotSamples = 32;
constexpr size_t kVarintBytes = 5;
constexpr size_t kSnapshotFrameBytes = 2 + kVarintBytes * (kMaxSnapshotSamples + 1);

struct SnapshotFrame {
    size_t used = 0;
    uint8_t bytes[kSnapshotFrameBytes];
    uint8_t samples = 0;
};

inline void put_byte(SnapshotFrame& frame, uint8_t value) {
    frame.bytes[frame.used++] = value;
}

inline void put_varint(SnapshotFrame& frame, uint64_t value) {
    while (value >= 0x80u) {
        put_byte(frame, static_cast<uint8_t>(value | 0x80u));
        value >>= 7;
    }
    put_byte(frame, static_cast<uint8_t>(value));
}

inline uint64_t zigzag(int64_t value) {
    return (static_cast<uint64_t>(value) << 1) ^ static_cast<uint64_t>(value >> 63);
}

inline bool encode_snapshot(int64_t client_time_ms,
                            const std::vector<int32_t>& samples,
                            SnapshotFrame& frame) {
    if (client_time_ms < 0 || samples.size() > kMaxSnapshotSamples) {
        return false;
    }
    frame.used = 0;
    frame.samples = static_cast<uint8_t>(samples.size());
    put_byte(frame, kSnapshotFormat);
    put_byte(frame, frame.samples);
    put_varint(frame, static_cast<uint64_t>(client_time_ms));
    int64_t previous = 0;
    for (const int32_t sample : samples) {
        put_varint(frame, zigzag(sample - previous));
        previous = sample;
    }
    return true;
}

inline std::string snapshot_hex(const SnapshotFrame& frame) {
    static const char kDigits[] = "0123456789abcdef";
    std::string out;
    out.reserve(frame.used * 2);
    for (size_t i = 0; i < frame.used; ++i) {
        out.push_back(kDigits[frame.bytes[i] >> 4]);
        out.push_back(kDigits[frame.bytes[i] & 0x0Fu]);
    }
    return out;
}

}  // namespace studio_udp
