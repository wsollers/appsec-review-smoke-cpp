#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "ballot.hpp"
#include "event_log.hpp"
#include "interest_grid.hpp"
#include "motion.hpp"
#include "pin_board.hpp"
#include "rail_track.hpp"
#include "rank_board.hpp"
#include "snapshot_codec.hpp"
#include "spectator.hpp"
#include "squad_table.hpp"
#include "udp_protocol.hpp"

namespace studio_udp {

constexpr uint8_t kOpCameraRail = 0x06;
constexpr uint8_t kOpSquad = 0x07;
constexpr uint8_t kOpMapPin = 0x08;
constexpr uint8_t kOpAimLead = 0x09;
constexpr uint8_t kOpLinkReport = 0x0A;
constexpr uint8_t kOpSnapshot = 0x0B;
constexpr uint8_t kOpInterest = 0x0C;
constexpr uint8_t kOpRank = 0x0D;
constexpr uint8_t kOpSpectate = 0x0E;
constexpr uint8_t kOpEventLog = 0x0F;
constexpr uint8_t kOpBallot = 0x10;

constexpr size_t kMaxToolSessions = 64;
constexpr size_t kMaxFeedFrameText = 512;
constexpr int64_t kMaxRailTimeMs = 600000;
constexpr int64_t kMaxRailCoordinate = 1000000;

using CvarMap = std::map<std::string, std::string>;

inline int64_t field_int(const nlohmann::json& obj, const char* key, int64_t fallback) {
    const auto it = obj.find(key);
    return (it != obj.end() && it->is_number_integer()) ? it->get<int64_t>() : fallback;
}

inline int64_t field_clamped(const nlohmann::json& obj, const char* key, int64_t fallback, int64_t low, int64_t high) {
    return std::min(std::max(field_int(obj, key, fallback), low), high);
}

inline std::string field_text(const nlohmann::json& obj, const char* key, const std::string& fallback = "") {
    const auto it = obj.find(key);
    return (it != obj.end() && it->is_string()) ? it->get<std::string>() : fallback;
}

inline int cvar_int(const CvarMap& cvars, const char* name, int fallback, int low, int high) {
    const auto it = cvars.find(name);
    if (it == cvars.end()) {
        return fallback;
    }
    const long value = std::strtol(it->second.c_str(), nullptr, 10);
    return static_cast<int>(std::min<long>(std::max<long>(value, low), high));
}

class SessionTools {
public:
    nlohmann::json handle(uint8_t opcode, const nlohmann::json& req, const CvarMap& cvars) {
        ++tick_;
        switch (opcode) {
            case kOpCameraRail:
                return on_camera_rail(req);
            case kOpSquad:
                return on_squad(req);
            case kOpMapPin:
                return on_map_pin(req, cvars);
            case kOpAimLead:
                return on_aim_lead(req, cvars);
            case kOpLinkReport:
                return on_link_report(req);
            case kOpSnapshot:
                return on_snapshot(req);
            case kOpInterest:
                return on_interest(req, cvars);
            case kOpRank:
                return on_rank(req);
            case kOpSpectate:
                return on_spectate(req);
            case kOpEventLog:
                return on_event_log(req);
            case kOpBallot:
                return on_ballot(req);
            default:
                return {
                    {"ok", false},
                    {"error", "unsupported_opcode"},
                };
        }
    }

private:
    enum EventKind : uint8_t { kEventNote = 0, kEventSquad = 1, kEventBallot = 2, kEventFeed = 3 };

    template <typename T>
    static T* session_slot(std::map<std::string, T>& table, const nlohmann::json& req) {
        const std::string session_id = field_text(req, "session_id", "local");
        if (table.size() >= kMaxToolSessions && table.count(session_id) == 0) {
            return nullptr;
        }
        return &table[session_id];
    }

    static nlohmann::json refuse(const char* op, const char* error) {
        return {
            {"ok", false},
            {"op", op},
            {"error", error},
        };
    }

    void note(uint8_t kind, const std::string& text) {
        events_.append(kind, static_cast<uint16_t>(tick_ & 0xFFFFu), text);
    }

    static std::vector<RailKey> read_rail_keys(const nlohmann::json& req) {
        std::vector<RailKey> keys;
        const auto it = req.find("keys");
        if (it == req.end() || !it->is_array()) {
            return keys;
        }
        for (size_t i = 0; i < it->size() && keys.size() <= kMaxRailKeys; ++i) {
            const nlohmann::json& entry = (*it)[i];
            RailKey key;
            key.time_ms = field_clamped(entry, "t", 0, 0, kMaxRailTimeMs);
            key.x = field_clamped(entry, "x", 0, -kMaxRailCoordinate, kMaxRailCoordinate);
            key.y = field_clamped(entry, "y", 0, -kMaxRailCoordinate, kMaxRailCoordinate);
            key.z = field_clamped(entry, "z", 0, -kMaxRailCoordinate, kMaxRailCoordinate);
            keys.push_back(key);
        }
        return keys;
    }

    static nlohmann::json rail_point(const RailKey& at) {
        return {
            {"t", at.time_ms},
            {"x", at.x},
            {"y", at.y},
            {"z", at.z},
        };
    }

    nlohmann::json on_camera_rail(const nlohmann::json& req) {
        RailPlayer* rail = session_slot(rails_, req);
        if (rail == nullptr) {
            return refuse("camera_rail", "too_many_sessions");
        }
        const std::string action = field_text(req, "action", "status");
        bool done = true;
        if (action == "load") {
            RailTrack track;
            done = build_rail_track(read_rail_keys(req), track);
            if (done) {
                rail->load(std::move(track));
            }
        } else if (action == "play") {
            done = rail->play();
        } else if (action == "hold") {
            done = rail->hold();
        } else if (action == "resume") {
            done = rail->resume();
        } else if (action == "stop") {
            rail->stop();
        } else if (action == "clear") {
            rail->clear();
        } else if (action == "step") {
            done = rail->advance(field_clamped(req, "step_ms", 16, 0, 60000));
        } else if (action != "status" && action != "sample") {
            return refuse("camera_rail", "unknown_action");
        }
        if (!done) {
            return refuse("camera_rail", "rail_rejected");
        }

        nlohmann::json reply = {
            {"ok", true},
            {"op", "camera_rail"},
            {"action", action},
            {"keys", rail->key_count()},
            {"playing", rail->playing()},
            {"position_ms", rail->position_ms()},
        };
        RailKey at;
        const int64_t at_ms = action == "sample" ? field_clamped(req, "at_ms", 0, 0, kMaxRailTimeMs) : rail->position_ms();
        if ((action == "sample" || action == "step") && rail->sample(at_ms, at)) {
            reply["point"] = rail_point(at);
        }
        return reply;
    }

    nlohmann::json on_squad(const nlohmann::json& req) {
        const std::string action = field_text(req, "action", "status");
        const std::string player = field_text(req, "player", "guest");
        const uint32_t id = static_cast<uint32_t>(field_clamped(req, "squad", 0, 0, 0xFFFFFFFFll));
        const Squad* squad = nullptr;
        bool done = true;
        if (action == "create") {
            squad = squads_.create(player, static_cast<size_t>(field_clamped(req, "capacity", 4, 0, 64)));
            done = squad != nullptr;
        } else if (action == "invite") {
            done = squads_.invite(id, player);
        } else if (action == "accept") {
            squad = squads_.accept(player);
            done = squad != nullptr;
        } else if (action == "leave") {
            done = squads_.leave(player);
        } else if (action == "merge") {
            done = squads_.merge(id, static_cast<uint32_t>(field_clamped(req, "from", 0, 0, 0xFFFFFFFFll)));
        } else if (action == "disband") {
            done = squads_.disband(id);
        } else if (action != "status") {
            return refuse("squad", "unknown_action");
        }
        if (!done) {
            return refuse("squad", "squad_rejected");
        }
        if (squad == nullptr) {
            squad = squads_.find(id);
        }

        nlohmann::json members = nlohmann::json::array();
        if (squad != nullptr) {
            for (const auto& member : squad->members) {
                members.push_back(member);
            }
        }
        if (action != "status") {
            note(kEventSquad, action + " " + player);
        }
        return {
            {"ok", true},
            {"op", "squad"},
            {"action", action},
            {"squad", squad != nullptr ? squad->id : 0u},
            {"members", members},
            {"squads", squads_.size()},
            {"pending_invites", squads_.pending_invites()},
        };
    }

    nlohmann::json on_map_pin(const nlohmann::json& req, const CvarMap& cvars) {
        const std::string action = field_text(req, "action", "list");
        const size_t limit = static_cast<size_t>(cvar_int(cvars, "sv_max_pins", 8, 1, 8));
        size_t slot = 0;
        bool done = true;
        if (action == "place") {
            MapPin pin;
            pin.owner = field_text(req, "player", "guest");
            pin.x = field_int(req, "x", 0);
            pin.y = field_int(req, "y", 0);
            done = pins_.place(pin, limit, slot);
        } else if (action == "remove") {
            slot = static_cast<size_t>(field_clamped(req, "slot", 0, 0, 255));
            done = pins_.remove(slot);
        } else if (action == "sweep") {
            done = pins_.sweep(field_text(req, "player", "guest")) > 0;
        } else if (action != "list") {
            return refuse("map_pin", "unknown_action");
        }
        if (!done) {
            return refuse("map_pin", "pin_rejected");
        }

        nlohmann::json pins = nlohmann::json::array();
        for (const auto& pin : pins_.pins()) {
            pins.push_back({
                {"player", pin.owner},
                {"x", pin.x},
                {"y", pin.y},
            });
        }
        return {
            {"ok", true},
            {"op", "map_pin"},
            {"action", action},
            {"slot", slot},
            {"pins", pins},
            {"limit", limit},
        };
    }

    nlohmann::json on_aim_lead(const nlohmann::json& req, const CvarMap& cvars) {
        LeadEstimator* lead = session_slot(leads_, req);
        if (lead == nullptr) {
            return refuse("aim_lead", "too_many_sessions");
        }
        lead->set_unit_scale(cvar_int(cvars, "phys_unit_scale", 16, 1, 128));
        lead->set_speed(field_int(req, "speed", lead->speed_cms()));
        lead->set_window(field_int(req, "window_ms", lead->window_ms()));
        const int64_t position = field_clamped(req, "position", 0, -kMaxRailCoordinate, kMaxRailCoordinate);
        return {
            {"ok", true},
            {"op", "aim_lead"},
            {"speed", lead->speed_cms()},
            {"window_ms", lead->window_ms()},
            {"aim", lead->aim_at(position)},
        };
    }

    nlohmann::json on_link_report(const nlohmann::json& req) {
        LinkStats* link = session_slot(links_, req);
        if (link == nullptr) {
            return refuse("link_report", "too_many_sessions");
        }
        if (!link->report(field_int(req, "rtt_us", 0), field_int(req, "lost", 0))) {
            return refuse("link_report", "invalid_report");
        }
        return {
            {"ok", true},
            {"op", "link_report"},
            {"rtt_us", link->rtt().smoothed_us()},
            {"deviation_us", link->rtt().deviation_us()},
            {"retry_after_us", link->retry_after_us()},
            {"lost", link->lost()},
            {"reports", link->reports()},
        };
    }

    nlohmann::json on_snapshot(const nlohmann::json& req) {
        std::vector<int32_t> samples;
        const auto it = req.find("samples");
        if (it != req.end() && it->is_array()) {
            for (size_t i = 0; i < it->size() && samples.size() <= kMaxSnapshotSamples; ++i) {
                const nlohmann::json& entry = (*it)[i];
                const int64_t value = entry.is_number_integer() ? entry.get<int64_t>() : 0;
                samples.push_back(static_cast<int32_t>(std::min<int64_t>(std::max<int64_t>(value, INT32_MIN), INT32_MAX)));
            }
        }
        SnapshotFrame frame;
        if (!encode_snapshot(field_int(req, "client_time_ms", 0), samples, frame)) {
            return refuse("snapshot", "invalid_snapshot");
        }
        return {
            {"ok", true},
            {"op", "snapshot"},
            {"samples", static_cast<int>(frame.samples)},
            {"bytes", frame.used},
            {"frame", snapshot_hex(frame)},
        };
    }

    nlohmann::json on_interest(const nlohmann::json& req, const CvarMap& cvars) {
        const int columns = cvar_int(cvars, "net_grid_columns", 16, 1, kMaxGridColumns);
        const int width = static_cast<int>(field_clamped(req, "width", 1024, 1, kMaxWorldWidth));
        const int margin = static_cast<int>(field_clamped(req, "margin", 0, 0, kMaxWorldWidth));
        GridPlan plan;
        if (!plan_grid(width, margin, columns, plan)) {
            return refuse("interest", "world_too_small");
        }
        std::vector<int> positions;
        const auto it = req.find("positions");
        if (it != req.end() && it->is_array()) {
            for (size_t i = 0; i < it->size() && positions.size() < 128; ++i) {
                const nlohmann::json& entry = (*it)[i];
                const int64_t x = entry.is_number_integer() ? entry.get<int64_t>() : 0;
                positions.push_back(static_cast<int>(std::min<int64_t>(std::max<int64_t>(x, 0), kMaxWorldWidth)));
            }
        }
        const int viewer = static_cast<int>(field_clamped(req, "viewer", 0, 0, kMaxWorldWidth));
        nlohmann::json nearby = nlohmann::json::array();
        for (const size_t index : grid_neighbours(plan, viewer, positions)) {
            nearby.push_back(index);
        }
        return {
            {"ok", true},
            {"op", "interest"},
            {"columns", plan.columns},
            {"cell", plan.cell},
            {"near", nearby},
        };
    }

    nlohmann::json on_rank(const nlohmann::json& req) {
        const std::string player = field_text(req, "player", "guest");
        int total = 0;
        if (!points_.award(player, field_int(req, "points", 0), total)) {
            return refuse("rank", "too_many_players");
        }
        return {
            {"ok", true},
            {"op", "rank"},
            {"player", player},
            {"points", total},
            {"rank", rank_label(rank_step(total))},
        };
    }

    nlohmann::json on_spectate(const nlohmann::json& req) {
        const std::string action = field_text(req, "action", "view");
        const std::string viewer = field_text(req, "player", "guest");
        const std::string feed = field_text(req, "feed", "main");
        bool done = true;
        if (action == "publish") {
            const std::string frame = field_text(req, "frame", "");
            done = hub_.publish(feed, frame.substr(0, clip_length(frame, kMaxFeedFrameText)));
        } else if (action == "retire") {
            done = hub_.retire(feed);
            if (done) {
                note(kEventFeed, "retire " + feed);
            }
        } else if (action == "attach") {
            done = hub_.attach(viewer, feed);
        } else if (action == "detach") {
            done = hub_.detach(viewer);
        } else if (action != "view") {
            return refuse("spectate", "unknown_action");
        }
        if (!done) {
            return refuse("spectate", "feed_rejected");
        }
        return {
            {"ok", true},
            {"op", "spectate"},
            {"action", action},
            {"feeds", hub_.feed_count()},
            {"view", hub_.view_line(viewer)},
        };
    }

    nlohmann::json on_event_log(const nlohmann::json& req) {
        const std::string text = field_text(req, "note", "");
        if (!text.empty()) {
            note(kEventNote, text);
        }
        nlohmann::json records = nlohmann::json::array();
        for (const auto& record : events_.records()) {
            records.push_back({
                {"kind", static_cast<int>(record.kind)},
                {"tick", static_cast<int>(record.tick)},
                {"text", record.text},
            });
        }
        return {
            {"ok", true},
            {"op", "event_log"},
            {"used", events_.used()},
            {"records", records},
        };
    }

    nlohmann::json on_ballot(const nlohmann::json& req) {
        const std::string action = field_text(req, "action", "status");
        const std::string voter = field_text(req, "player", "guest");
        bool done = true;
        bool passed = false;
        if (action == "open") {
            done = ballot_.open(field_text(req, "topic", "map_change"));
        } else if (action == "cast") {
            done = ballot_.cast(voter, field_int(req, "approve", 1) != 0);
        } else if (action == "withdraw") {
            done = ballot_.withdraw(voter);
        } else if (action == "close") {
            done = ballot_.close();
        } else if (action == "reopen") {
            done = ballot_.reopen();
        } else if (action == "finish") {
            done = ballot_.finish(passed);
            if (done) {
                note(kEventBallot, ballot_.topic() + (passed ? " passed" : " failed"));
            }
        } else if (action != "status") {
            return refuse("ballot", "unknown_action");
        }
        if (!done) {
            return refuse("ballot", "ballot_rejected");
        }
        return {
            {"ok", true},
            {"op", "ballot"},
            {"action", action},
            {"topic", ballot_.topic()},
            {"phase", ballot_.phase_name()},
            {"voters", ballot_.voters()},
            {"approvals", ballot_.approvals()},
            {"passed", passed},
        };
    }

    uint64_t tick_ = 0;
    std::map<std::string, RailPlayer> rails_;
    std::map<std::string, LeadEstimator> leads_;
    std::map<std::string, LinkStats> links_;
    SquadTable squads_;
    PinBoard pins_;
    PointLedger points_;
    SpectatorHub hub_;
    EventLog events_;
    Ballot ballot_;
};

}  // namespace studio_udp
