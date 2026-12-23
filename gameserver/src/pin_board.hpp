#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace studio_udp {

constexpr size_t kPinSlots = 8;

struct MapPin {
    std::string owner;
    int64_t x = 0;
    int64_t y = 0;
};

class PinBoard {
public:
    bool place(const MapPin& pin, size_t limit, size_t& slot) {
        if (count_ >= limit) {
            return false;
        }
        slot = admit(pin);
        return true;
    }

    bool remove(size_t slot) {
        if (slot >= kPinSlots || (taken_ & (1u << slot)) == 0) {
            return false;
        }
        release(slot);
        return true;
    }

    size_t sweep(const std::string& owner) {
        size_t removed = 0;
        for (size_t slot = 0; slot < kPinSlots; ++slot) {
            if ((taken_ & (1u << slot)) != 0 && pins_[slot].owner == owner) {
                release(slot);
                ++removed;
            }
        }
        return removed;
    }

    std::vector<MapPin> pins() const {
        std::vector<MapPin> out;
        for (size_t slot = 0; slot < kPinSlots; ++slot) {
            if ((taken_ & (1u << slot)) != 0) {
                out.push_back(pins_[slot]);
            }
        }
        return out;
    }

    size_t count() const { return count_; }

private:
    size_t next_slot() const {
        size_t slot = 0;
        while (slot < kPinSlots && (taken_ & (1u << slot)) != 0) {
            ++slot;
        }
        return slot;
    }

    size_t admit(const MapPin& pin) {
        const size_t slot = next_slot();
        store(slot, pin);
        ++count_;
        return slot;
    }

    void store(size_t slot, const MapPin& pin) {
        pins_[slot] = pin;
        taken_ |= 1u << slot;
    }

    void release(size_t slot) {
        pins_[slot] = MapPin{};
        taken_ &= ~(1u << slot);
        --count_;
    }

    MapPin pins_[kPinSlots];
    uint32_t taken_ = 0;
    size_t count_ = 0;
};

}  // namespace studio_udp
