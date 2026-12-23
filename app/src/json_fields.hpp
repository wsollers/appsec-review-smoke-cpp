#pragma once

#include "media.hpp"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>

namespace camera {

inline int64_t int_field(const json& obj, const char* key, int64_t fallback) {
    const auto it = obj.find(key);
    return (it != obj.end() && it->is_number_integer()) ? it->get<int64_t>() : fallback;
}

inline int clamped_field(const json& obj, const char* key, int fallback, int low, int high) {
    return static_cast<int>(std::min<int64_t>(std::max<int64_t>(int_field(obj, key, fallback), low), high));
}

inline int clamped_item(const json& item, int low, int high) {
    const int64_t value = item.is_number_integer() ? item.get<int64_t>() : 0;
    return static_cast<int>(std::min<int64_t>(std::max<int64_t>(value, low), high));
}

inline std::string text_field(const json& obj, const char* key, const char* fallback) {
    const auto it = obj.find(key);
    return (it != obj.end() && it->is_string()) ? it->get<std::string>() : std::string(fallback);
}

inline size_t list_length(const json& obj, const char* key) {
    const auto it = obj.find(key);
    return (it != obj.end() && it->is_array()) ? it->size() : 0;
}

} // namespace camera
