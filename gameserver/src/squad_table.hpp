#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace studio_udp {

constexpr size_t kMaxSquads = 16;
constexpr size_t kMaxSquadSize = 8;
constexpr size_t kMaxSquadInvites = 64;

struct Squad {
    uint32_t id = 0;
    size_t capacity = kMaxSquadSize;
    std::vector<std::string> members;
};

struct SquadInvite {
    std::string player;
    Squad* squad = nullptr;
};

class SquadTable {
public:
    const Squad* create(const std::string& leader, size_t capacity) {
        if (squads_.size() >= kMaxSquads || squad_of(leader) != nullptr) {
            return nullptr;
        }
        auto squad = std::make_unique<Squad>();
        squad->id = ++next_id_;
        squad->capacity = std::min(std::max<size_t>(capacity, 2), kMaxSquadSize);
        squad->members.push_back(leader);
        const Squad* created = squad.get();
        squads_[created->id] = std::move(squad);
        return created;
    }

    bool invite(uint32_t id, const std::string& player) {
        const auto it = squads_.find(id);
        if (it == squads_.end() || invites_.size() >= kMaxSquadInvites) {
            return false;
        }
        withdraw_invite(player);
        invites_.push_back({player, it->second.get()});
        return true;
    }

    const Squad* accept(const std::string& player) {
        const auto it = std::find_if(invites_.begin(), invites_.end(), [&](const SquadInvite& entry) {
            return entry.player == player;
        });
        if (it == invites_.end() || squad_of(player) != nullptr) {
            return nullptr;
        }
        Squad* squad = it->squad;
        invites_.erase(it);
        if (squad->members.size() >= squad->capacity) {
            return nullptr;
        }
        squad->members.push_back(player);
        close_if_full(squad);
        return squad;
    }

    bool leave(const std::string& player) {
        Squad* squad = squad_of(player);
        if (squad == nullptr) {
            return false;
        }
        squad->members.erase(std::find(squad->members.begin(), squad->members.end(), player));
        if (squad->members.empty()) {
            return disband(squad->id);
        }
        return true;
    }

    bool merge(uint32_t into_id, uint32_t from_id) {
        const auto into = squads_.find(into_id);
        const auto from = squads_.find(from_id);
        if (into == squads_.end() || from == squads_.end() || into == from) {
            return false;
        }
        Squad* target = into->second.get();
        const auto& moving = from->second->members;
        if (target->members.size() + moving.size() > target->capacity) {
            return false;
        }
        target->members.insert(target->members.end(), moving.begin(), moving.end());
        squads_.erase(from);
        close_if_full(target);
        return true;
    }

    bool disband(uint32_t id) {
        const auto it = squads_.find(id);
        if (it == squads_.end()) {
            return false;
        }
        drop_invites(it->second.get());
        squads_.erase(it);
        return true;
    }

    const Squad* find(uint32_t id) const {
        const auto it = squads_.find(id);
        return it == squads_.end() ? nullptr : it->second.get();
    }

    size_t size() const { return squads_.size(); }
    size_t pending_invites() const { return invites_.size(); }

private:
    Squad* squad_of(const std::string& player) const {
        for (const auto& kv : squads_) {
            const auto& members = kv.second->members;
            if (std::find(members.begin(), members.end(), player) != members.end()) {
                return kv.second.get();
            }
        }
        return nullptr;
    }

    void withdraw_invite(const std::string& player) {
        invites_.erase(std::remove_if(invites_.begin(), invites_.end(),
                                      [&](const SquadInvite& entry) { return entry.player == player; }),
                       invites_.end());
    }

    void drop_invites(const Squad* squad) {
        invites_.erase(std::remove_if(invites_.begin(), invites_.end(),
                                      [&](const SquadInvite& entry) { return entry.squad == squad; }),
                       invites_.end());
    }

    void close_if_full(const Squad* squad) {
        if (squad->members.size() >= squad->capacity) {
            drop_invites(squad);
        }
    }

    std::map<uint32_t, std::unique_ptr<Squad>> squads_;
    std::vector<SquadInvite> invites_;
    uint32_t next_id_ = 0;
};

}  // namespace studio_udp
