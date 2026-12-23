#pragma once

#include <algorithm>
#include <cstddef>
#include <vector>

namespace studio_udp {

constexpr int kMaxWorldWidth = 4096;
constexpr int kMaxGridColumns = 64;

struct GridPlan {
    int origin = 0;
    int columns = 1;
    int cell = 1;
};

inline bool plan_grid(int width, int margin, int columns, GridPlan& plan) {
    const int usable = width - 2 * margin;
    if (usable < columns / 2) {
        return false;
    }
    plan.origin = margin;
    plan.columns = columns;
    plan.cell = (usable + columns / 2) / columns;
    return true;
}

inline int grid_column(const GridPlan& plan, int x) {
    const int column = (x - plan.origin) / plan.cell;
    return std::min(std::max(column, 0), plan.columns - 1);
}

inline std::vector<size_t> grid_neighbours(const GridPlan& plan, int viewer, const std::vector<int>& positions) {
    const int home = grid_column(plan, viewer);
    std::vector<size_t> out;
    for (size_t i = 0; i < positions.size(); ++i) {
        const int column = grid_column(plan, positions[i]);
        if (column >= home - 1 && column <= home + 1) {
            out.push_back(i);
        }
    }
    return out;
}

}  // namespace studio_udp
