#include "crash_trace.hpp"
#include "json_fields.hpp"
#include <map>
#include <memory>
#include <string>
#include <vector>

using camera::json;
using camera::Problem;

namespace {

bool within_depth(const json& crumbs, int depth) {
    if (depth > camera::kMaxCrumbDepth) return false;
    for (size_t i = 0; i < crumbs.size(); ++i) {
        const json& crumb = crumbs[i];
        if (camera::list_length(crumb, "children") > 0 && !within_depth(crumb.at("children"), depth + 1)) {
            return false;
        }
    }
    return true;
}

class CrumbWriter {
public:
    json write(const json& crumbs) {
        walk(crumbs, 0);
        return rows_;
    }

private:
    void walk(const json& crumbs, int depth) {
        for (size_t i = 0; i < crumbs.size() && rows_.size() < camera::kMaxCrumbRows; ++i) {
            const json& crumb = crumbs[i];
            enter(depth, static_cast<int>(i));
            rows_.push_back(json{{"at", path_text(depth)}, {"name", camera::text_field(crumb, "name", "event")}});
            if (camera::list_length(crumb, "children") > 0) walk(crumb.at("children"), depth + 1);
        }
    }

    void enter(int depth, int position) {
        path_[depth] = position;
    }

    std::string path_text(int depth) const {
        std::string out = std::to_string(path_[0]);
        for (int level = 1; level <= depth; ++level) {
            out += "." + std::to_string(path_[level]);
        }
        return out;
    }

    int path_[camera::kMaxCrumbDepth] = {};
    json rows_ = json::array();
};

struct ScopeFrame {
    std::string name;
    ScopeFrame* parent = nullptr;
    bool closed = false;
};

class ScopeTracker {
public:
    bool enter(const std::string& name) {
        auto frame = std::make_unique<ScopeFrame>();
        frame->name = name;
        frame->parent = current_;
        current_ = frame.get();
        frames_.push_back(std::move(frame));
        ++open_[name];
        return true;
    }

    bool leave(const std::string& name) {
        if (open_count(name) == 0) return false;
        unwind_to(name);
        close_current();
        return true;
    }

    bool retitle(const std::string& name) {
        if (current_ == nullptr) return false;
        --open_[current_->name];
        current_->name = name;
        ++open_[name];
        return true;
    }

    bool reset() {
        while (current_ != nullptr) close_current();
        return true;
    }

    json frames() const {
        json out = json::array();
        for (const auto& frame : frames_) {
            out.push_back(json{{"name", frame->name}, {"closed", frame->closed}});
        }
        return out;
    }

private:
    size_t open_count(const std::string& name) const {
        const auto it = open_.find(name);
        return it == open_.end() ? 0 : it->second;
    }

    void unwind_to(const std::string& name) {
        while (current_->name != name) {
            close_current();
        }
    }

    void close_current() {
        --open_[current_->name];
        current_->closed = true;
        current_ = current_->parent;
    }

    std::vector<std::unique_ptr<ScopeFrame>> frames_;
    std::map<std::string, size_t> open_;
    ScopeFrame* current_ = nullptr;
};

json replay_scopes(const json& events) {
    ScopeTracker tracker;
    size_t refused = 0;
    for (size_t i = 0; i < events.size(); ++i) {
        const std::string op = camera::text_field(events[i], "op", "enter");
        const std::string name = camera::text_field(events[i], "name", "main");
        bool done = false;
        if (op == "enter") done = tracker.enter(name);
        else if (op == "leave") done = tracker.leave(name);
        else if (op == "retitle") done = tracker.retitle(name);
        else if (op == "reset") done = tracker.reset();
        if (!done) ++refused;
    }
    return json{{"frames", tracker.frames()}, {"refused", refused}};
}

} // namespace

namespace camera {

json build_crash_trace(const json& body) {
    json out{{"crumbs", json::array()}};
    if (list_length(body, "crumbs") > 0) {
        const json& crumbs = body.at("crumbs");
        if (!within_depth(crumbs, 1)) throw Problem(400, "crash breadcrumbs nest too deeply");
        out["crumbs"] = CrumbWriter().write(crumbs);
    }
    if (list_length(body, "scopes") > kMaxScopeEvents) throw Problem(413, "too many crash scopes");
    if (list_length(body, "scopes") > 0) out["scopes"] = replay_scopes(body.at("scopes"));
    return out;
}

} // namespace camera
