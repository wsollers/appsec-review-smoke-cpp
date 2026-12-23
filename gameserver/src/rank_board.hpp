#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>

namespace studio_udp {

constexpr int kPointsPerStep = 100;
constexpr int64_t kPointCap = 102399;
constexpr size_t kMaxRankedPlayers = 256;

struct RankTitle {
    const char* name;
    int division;
};

constexpr RankTitle kRankTitles[] = {
    {"Scout", 4},    {"Scout", 3},    {"Scout", 2},    {"Scout", 1},
    {"Runner", 4},   {"Runner", 3},   {"Runner", 2},   {"Runner", 1},
    {"Ranger", 4},   {"Ranger", 3},   {"Ranger", 2},   {"Ranger", 1},
    {"Vanguard", 4}, {"Vanguard", 3}, {"Vanguard", 2}, {"Vanguard", 1},
    {"Warden", 4},   {"Warden", 3},   {"Warden", 2},   {"Warden", 1},
    {"Marshal", 4},  {"Marshal", 3},  {"Marshal", 2},  {"Marshal", 1},
    {"Champion", 4}, {"Champion", 3}, {"Champion", 2}, {"Champion", 1},
    {"Paragon", 4},  {"Paragon", 3},  {"Paragon", 2},  {"Paragon", 1},
};

inline int rank_step(int points) {
    const int scaled = points / kPointsPerStep;
    int step = 0;
    while ((step + 1) * (step + 1) <= scaled) {
        ++step;
    }
    return step;
}

inline std::string rank_label(int step) {
    const RankTitle title = kRankTitles[step];
    return std::string(title.name) + " " + std::to_string(title.division);
}

class PointLedger {
public:
    bool award(const std::string& player, int64_t delta, int& total) {
        if (points_.size() >= kMaxRankedPlayers && points_.count(player) == 0) {
            return false;
        }
        const int64_t change = std::min(std::max(delta, -kPointCap), kPointCap);
        int& points = points_[player];
        points = static_cast<int>(std::min(std::max<int64_t>(points + change, 0), kPointCap));
        total = points;
        return true;
    }

private:
    std::map<std::string, int> points_;
};

}  // namespace studio_udp
