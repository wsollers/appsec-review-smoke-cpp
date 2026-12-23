#include "save_index.hpp"
#include "save_crash.hpp"
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>
#include <vector>

using camera::json;
using camera::Problem;

namespace {

constexpr uint16_t kTagLabelText = 0x0010;
constexpr uint16_t kTagLabelItems = 0x0011;
constexpr uint16_t kTagPalette = 0x0020;
constexpr uint16_t kTagPixels = 0x0021;
constexpr uint16_t kTagNextThumbnail = 0x0022;

constexpr uint8_t kMaxSaveChunks = 8;
constexpr size_t kLabelTextReserve = 2048;
constexpr size_t kMaxLabelText = 3072;
constexpr size_t kLabelItemBytes = 3;
constexpr size_t kColorBytes = 3;

uint8_t byte_at(std::string_view data, size_t offset) {
    return static_cast<uint8_t>(data[offset]);
}

uint16_t read_be16(std::string_view data, size_t offset) {
    return static_cast<uint16_t>((byte_at(data, offset) << 8) | byte_at(data, offset + 1));
}

bool printable(std::string_view text) {
    for (const char c : text) {
        if (c < 0x20 || c > 0x7E) return false;
    }
    return true;
}

class LabelIndex {
public:
    LabelIndex() { text_.reserve(kLabelTextReserve); }

    bool add_text(std::string_view chunk) {
        if (chunk.size() > kMaxLabelText - text_.size() || !printable(chunk)) return false;
        text_.append(chunk.data(), chunk.size());
        return true;
    }

    bool add_items(std::string_view chunk) {
        if (chunk.size() % kLabelItemBytes != 0) return false;
        for (size_t at = 0; at < chunk.size(); at += kLabelItemBytes) {
            const size_t offset = read_be16(chunk, at);
            const size_t length = byte_at(chunk, at + 2);
            if (offset + length > text_.size()) return false;
            labels_.push_back(std::string_view(text_).substr(offset, length));
        }
        return true;
    }

    std::vector<std::string> names() const {
        std::vector<std::string> out;
        out.reserve(labels_.size());
        for (const auto& label : labels_) {
            out.emplace_back(label);
        }
        return out;
    }

private:
    std::string text_;
    std::vector<std::string_view> labels_;
};

struct PaletteColor {
    uint8_t red = 0;
    uint8_t green = 0;
    uint8_t blue = 0;
};

class Thumbnail {
public:
    bool set_palette(std::string_view chunk) {
        if (!pixels_.empty() || chunk.size() % kColorBytes != 0) return false;
        std::vector<PaletteColor> colors(chunk.size() / kColorBytes);
        for (size_t i = 0; i < colors.size(); ++i) {
            colors[i].red = byte_at(chunk, i * kColorBytes);
            colors[i].green = byte_at(chunk, i * kColorBytes + 1);
            colors[i].blue = byte_at(chunk, i * kColorBytes + 2);
        }
        palette_ = std::move(colors);
        return true;
    }

    bool add_pixels(std::string_view chunk) {
        for (size_t i = 0; i < chunk.size(); ++i) {
            if (byte_at(chunk, i) >= palette_.size()) return false;
        }
        for (size_t i = 0; i < chunk.size(); ++i) pixels_.push_back(byte_at(chunk, i));
        return true;
    }

    bool next() {
        pixels_.clear();
        return true;
    }

    std::vector<int> colors() const {
        std::vector<int> out;
        out.reserve(pixels_.size());
        for (const uint8_t pixel : pixels_) {
            const PaletteColor color = palette_[pixel];
            out.push_back(color.red * 65536 + color.green * 256 + color.blue);
        }
        return out;
    }

private:
    std::vector<PaletteColor> palette_;
    std::vector<uint8_t> pixels_;
};

} // namespace

namespace camera {

json index_save_container(const std::string& raw) {
    if (raw.size() > kMaxSaveWireBytes) throw Problem(413, "save container exceeds wire limit");
    if (raw.size() < 14 || raw.compare(0, 4, "SAV1") != 0 || raw[4] != 1) {
        throw Problem(400, "invalid save container header");
    }
    const std::string_view data(raw);
    const uint8_t chunk_count = byte_at(data, 5);
    if (chunk_count > kMaxSaveChunks) throw Problem(400, "invalid save metadata chunk count");

    LabelIndex labels;
    Thumbnail thumbnail;
    int refused = 0;
    size_t pos = 14;
    for (uint8_t i = 0; i < chunk_count; ++i) {
        if (data.size() - pos < 4) throw Problem(400, "invalid save metadata chunk");
        const uint16_t tag = read_be16(data, pos);
        const size_t length = read_be16(data, pos + 2);
        pos += 4;
        if (length > static_cast<size_t>(kMaxSaveMetaBytes) || length > data.size() - pos) {
            throw Problem(400, "invalid save metadata chunk");
        }
        const std::string_view chunk = data.substr(pos, length);
        pos += length;

        bool taken = true;
        if (tag == kTagLabelText) taken = labels.add_text(chunk);
        else if (tag == kTagLabelItems) taken = labels.add_items(chunk);
        else if (tag == kTagPalette) taken = thumbnail.set_palette(chunk);
        else if (tag == kTagPixels) taken = thumbnail.add_pixels(chunk);
        else if (tag == kTagNextThumbnail) taken = thumbnail.next();
        if (!taken) ++refused;
    }

    return json{
        {"chunks", static_cast<int>(chunk_count)},
        {"refused", refused},
        {"labels", labels.names()},
        {"thumbnail", thumbnail.colors()},
    };
}

} // namespace camera
