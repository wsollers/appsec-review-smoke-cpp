#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>

namespace studio_udp {

constexpr size_t kMaxFeeds = 16;
constexpr uint8_t kMaxFeedViewers = 16;

struct SpectatorFeed {
    std::string name;
    std::string frame;
    uint64_t frame_number = 0;
    uint8_t viewers = 0;
    bool retired = false;
};

class SpectatorHub {
public:
    bool publish(const std::string& name, const std::string& frame) {
        auto it = feeds_.find(name);
        if (it == feeds_.end()) {
            if (feeds_.size() >= kMaxFeeds) {
                return false;
            }
            it = feeds_.emplace(name, std::make_unique<SpectatorFeed>()).first;
            it->second->name = name;
        }
        it->second->frame = frame;
        it->second->retired = false;
        ++it->second->frame_number;
        return true;
    }

    bool retire(const std::string& name) {
        const auto it = feeds_.find(name);
        if (it == feeds_.end() || it->second->retired) {
            return false;
        }
        it->second->retired = true;
        if (it->second->viewers == 0) {
            feeds_.erase(it);
        }
        return true;
    }

    bool attach(const std::string& viewer, const std::string& name) {
        const auto it = feeds_.find(name);
        if (it == feeds_.end() || it->second->retired) {
            return false;
        }
        SpectatorFeed* feed = it->second.get();
        const auto current = watching_.find(viewer);
        if (current != watching_.end() && current->second == feed) {
            return true;
        }
        if (feed->viewers >= kMaxFeedViewers) {
            return false;
        }
        detach(viewer);
        ++feed->viewers;
        watching_[viewer] = feed;
        return true;
    }

    bool detach(const std::string& viewer) {
        const auto it = watching_.find(viewer);
        if (it == watching_.end()) {
            return false;
        }
        SpectatorFeed* feed = it->second;
        watching_.erase(it);
        if (--feed->viewers == 0 && feed->retired) {
            feeds_.erase(feeds_.find(feed->name));
        }
        return true;
    }

    const SpectatorFeed* view(const std::string& viewer) const {
        const auto it = watching_.find(viewer);
        return it == watching_.end() ? nullptr : it->second;
    }

    std::string view_line(const std::string& viewer) const {
        const SpectatorFeed* feed = view(viewer);
        if (feed == nullptr) {
            return "";
        }
        return feed->name + "#" + std::to_string(feed->frame_number) + ":" + feed->frame;
    }

    size_t feed_count() const { return feeds_.size(); }

private:
    std::map<std::string, std::unique_ptr<SpectatorFeed>> feeds_;
    std::map<std::string, SpectatorFeed*> watching_;
};

}  // namespace studio_udp
