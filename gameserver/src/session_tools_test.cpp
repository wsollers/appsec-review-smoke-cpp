#ifdef NDEBUG
#undef NDEBUG
#endif
#include "session_tools.hpp"

#include <cassert>
#include <string>

using nlohmann::json;
using namespace studio_udp;

namespace {

CvarMap cvars = {{"sv_max_pins", "2"}, {"net_grid_columns", "8"}};

json call(SessionTools& tools, uint8_t opcode, const json& req) {
    return tools.handle(opcode, req, cvars);
}

bool accepted(const json& reply) {
    return reply["ok"].get<bool>();
}

void test_camera_rail() {
    SessionTools tools;
    json keys = json::array();
    keys.push_back({{"t", 1000}, {"x", 100}, {"y", 0}, {"z", -50}});
    keys.push_back({{"t", 0}, {"x", 0}, {"y", 20}, {"z", 50}});
    keys.push_back({{"t", 2000}, {"x", 300}, {"y", 0}, {"z", -50}});

    json reply = call(tools, kOpCameraRail, {{"action", "load"}, {"keys", keys}});
    assert(accepted(reply));
    assert(reply["keys"].get<int>() == 3);

    reply = call(tools, kOpCameraRail, {{"action", "sample"}, {"at_ms", 500}});
    assert(reply["point"]["x"].get<int>() == 50);
    assert(reply["point"]["y"].get<int>() == 10);
    reply = call(tools, kOpCameraRail, {{"action", "sample"}, {"at_ms", 1500}});
    assert(reply["point"]["x"].get<int>() == 200);
    reply = call(tools, kOpCameraRail, {{"action", "sample"}, {"at_ms", 9000}});
    assert(reply["point"]["x"].get<int>() == 300);

    assert(!accepted(call(tools, kOpCameraRail, {{"action", "step"}, {"step_ms", 250}})));
    assert(accepted(call(tools, kOpCameraRail, {{"action", "play"}})));
    reply = call(tools, kOpCameraRail, {{"action", "step"}, {"step_ms", 250}});
    assert(reply["position_ms"].get<int>() == 250);
    assert(reply["point"]["x"].get<int>() == 25);
    assert(accepted(call(tools, kOpCameraRail, {{"action", "hold"}})));
    assert(accepted(call(tools, kOpCameraRail, {{"action", "resume"}})));
    reply = call(tools, kOpCameraRail, {{"action", "step"}, {"step_ms", 60000}});
    assert(reply["position_ms"].get<int>() == 2000);
    assert(!reply["playing"].get<bool>());

    json one = json::array();
    one.push_back({{"t", 0}, {"x", 1}});
    assert(!accepted(call(tools, kOpCameraRail, {{"action", "load"}, {"keys", one}})));
}

void test_squads() {
    SessionTools tools;
    json reply = call(tools, kOpSquad, {{"action", "create"}, {"player", "alice"}, {"capacity", 3}});
    const int first = reply["squad"].get<int>();
    assert(accepted(call(tools, kOpSquad, {{"action", "invite"}, {"squad", first}, {"player", "bob"}})));
    reply = call(tools, kOpSquad, {{"action", "accept"}, {"player", "bob"}});
    assert(accepted(reply));
    assert(reply["members"].size() == 2);
    assert(!accepted(call(tools, kOpSquad, {{"action", "accept"}, {"player", "bob"}})));

    reply = call(tools, kOpSquad, {{"action", "create"}, {"player", "carol"}});
    const int second = reply["squad"].get<int>();
    reply = call(tools, kOpSquad, {{"action", "merge"}, {"squad", first}, {"from", second}});
    assert(accepted(reply));
    assert(reply["members"].size() == 3);
    assert(reply["squads"].get<int>() == 1);

    assert(accepted(call(tools, kOpSquad, {{"action", "disband"}, {"squad", first}})));
    reply = call(tools, kOpSquad, {{"action", "status"}});
    assert(reply["squads"].get<int>() == 0);
}

void test_map_pins() {
    SessionTools tools;
    assert(accepted(call(tools, kOpMapPin, {{"action", "place"}, {"player", "alice"}, {"x", 5}})));
    json reply = call(tools, kOpMapPin, {{"action", "place"}, {"player", "bob"}, {"x", 6}});
    assert(reply["slot"].get<int>() == 1);
    assert(!accepted(call(tools, kOpMapPin, {{"action", "place"}, {"player", "bob"}})));
    assert(accepted(call(tools, kOpMapPin, {{"action", "remove"}, {"slot", 0}})));
    assert(accepted(call(tools, kOpMapPin, {{"action", "sweep"}, {"player", "bob"}})));
    reply = call(tools, kOpMapPin, {{"action", "list"}});
    assert(reply["pins"].empty());
}

void test_motion() {
    SessionTools tools;
    json reply = call(tools, kOpAimLead, {{"speed", 600}, {"window_ms", 500}, {"position", 100}});
    assert(reply["aim"].get<int>() == 4900);
    reply = call(tools, kOpAimLead, {{"speed", 50000}});
    assert(reply["speed"].get<int>() == 10000);

    for (int i = 0; i < 60; ++i) {
        reply = call(tools, kOpLinkReport, {{"rtt_us", 40000}, {"lost", 1}});
    }
    assert(reply["rtt_us"].get<int>() >= 40000 && reply["rtt_us"].get<int>() < 41000);
    assert(reply["lost"].get<int>() == 60);
    assert(!accepted(call(tools, kOpLinkReport, {{"rtt_us", 0}})));
}

void test_snapshot_and_interest() {
    SessionTools tools;
    json reply = call(tools, kOpSnapshot, {{"client_time_ms", 300}, {"samples", {1, 0, 64}}});
    assert(reply["frame"] == "0203ac0202018001");

    reply = call(tools, kOpInterest, {{"width", 800}, {"viewer", 150}, {"positions", {0, 199, 250, 350, 799}}});
    assert(reply["cell"].get<int>() == 100);
    assert(reply["near"].size() == 3);
}

void test_rank() {
    SessionTools tools;
    json reply = call(tools, kOpRank, {{"player", "alice"}, {"points", 399}});
    assert(reply["rank"] == "Scout 3");
    reply = call(tools, kOpRank, {{"player", "alice"}, {"points", 1}});
    assert(reply["rank"] == "Scout 2");
    reply = call(tools, kOpRank, {{"player", "alice"}, {"points", -1000}});
    assert(reply["points"].get<int>() == 0);
}

void test_spectators_and_events() {
    SessionTools tools;
    assert(accepted(call(tools, kOpSpectate, {{"action", "publish"}, {"feed", "main"}, {"frame", "f1"}})));
    json reply = call(tools, kOpSpectate, {{"action", "attach"}, {"feed", "main"}, {"player", "bob"}});
    assert(reply["view"] == "main#1:f1");
    assert(accepted(call(tools, kOpSpectate, {{"action", "detach"}, {"player", "bob"}})));
    assert(accepted(call(tools, kOpSpectate, {{"action", "retire"}, {"feed", "main"}})));
    assert(!accepted(call(tools, kOpSpectate, {{"action", "attach"}, {"feed", "main"}, {"player", "bob"}})));

    reply = call(tools, kOpEventLog, {{"note", "round started"}});
    assert(reply["records"].size() == 2);
    assert(reply["records"][0]["text"] == "retire main");
    assert(reply["records"][1]["text"] == "round started");

    const std::string prefix(kMaxEventText - 1, 'a');
    reply = call(tools, kOpEventLog, {{"note", prefix + "\xC3\xA9"}});
    assert(reply["records"][reply["records"].size() - 1]["text"] == prefix);
}

void test_ballot() {
    SessionTools tools;
    assert(accepted(call(tools, kOpBallot, {{"action", "open"}, {"topic", "surrender"}})));
    assert(accepted(call(tools, kOpBallot, {{"action", "cast"}, {"player", "alice"}})));
    assert(accepted(call(tools, kOpBallot, {{"action", "cast"}, {"player", "bob"}, {"approve", 0}})));
    assert(accepted(call(tools, kOpBallot, {{"action", "cast"}, {"player", "bob"}, {"approve", 1}})));
    assert(accepted(call(tools, kOpBallot, {{"action", "close"}})));
    const json reply = call(tools, kOpBallot, {{"action", "finish"}});
    assert(reply["passed"].get<bool>());
    assert(reply["phase"] == "idle");
}

}  // namespace

int main() {
    test_camera_rail();
    test_squads();
    test_map_pins();
    test_motion();
    test_snapshot_and_interest();
    test_rank();
    test_spectators_and_events();
    test_ballot();

    SessionTools tools;
    const json reply = call(tools, 0x7F, json::object());
    assert(!accepted(reply));
    assert(reply["error"] == "unsupported_opcode");
    return 0;
}
