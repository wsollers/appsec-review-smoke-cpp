#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace studio_udp {

constexpr size_t kEventLogBytes = 512;
constexpr size_t kEventHeaderBytes = 4;
constexpr size_t kMaxEventText = 240;

struct EventRecord {
    uint8_t kind = 0;
    uint16_t tick = 0;
    std::string text;
};

inline size_t clip_length(const std::string& text, size_t limit) {
    if (text.size() <= limit) {
        return text.size();
    }
    size_t length = limit;
    while (length > 0 && (static_cast<uint8_t>(text[length]) & 0xC0u) == 0x80u) {
        --length;
    }
    return length;
}

class EventLog {
public:
    void append(uint8_t kind, uint16_t tick, const std::string& text) {
        const size_t length = clip_length(text, kMaxEventText);
        const size_t entry = kEventHeaderBytes + length;
        while (used_ + entry > kEventLogBytes) {
            drop_oldest();
        }
        put(static_cast<uint8_t>(entry));
        put(kind);
        put(static_cast<uint8_t>(tick >> 8));
        put(static_cast<uint8_t>(tick & 0xFFu));
        for (size_t i = 0; i < length; ++i) {
            put(static_cast<uint8_t>(text[i]));
        }
    }

    std::vector<EventRecord> records() const {
        std::vector<EventRecord> out;
        size_t at = 0;
        while (at < used_) {
            const size_t entry = bytes_[at];
            EventRecord record;
            record.kind = bytes_[at + 1];
            record.tick = static_cast<uint16_t>((bytes_[at + 2] << 8) | bytes_[at + 3]);
            record.text.assign(reinterpret_cast<const char*>(bytes_ + at + kEventHeaderBytes),
                               entry - kEventHeaderBytes);
            out.push_back(record);
            at += entry;
        }
        return out;
    }

    size_t used() const { return used_; }

private:
    void put(uint8_t value) { bytes_[used_++] = value; }

    void drop_oldest() {
        const size_t entry = bytes_[0];
        used_ -= entry;
        std::memmove(bytes_, bytes_ + entry, used_);
    }

    uint8_t bytes_[kEventLogBytes] = {};
    size_t used_ = 0;
};

}  // namespace studio_udp
