#include "camera_path.hpp"
#include "crash_trace.hpp"
#include "save_index.hpp"
#include "telemetry_digest.hpp"
#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using camera::json;

namespace {

void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

template <class F>
void rejected(int status, F operation) {
    try {
        operation();
    } catch (const camera::Problem& p) {
        check(p.status == status, "unexpected rejection status");
        return;
    }
    throw std::runtime_error("expected rejection");
}

int number(const json& value) {
    return value.get<int>();
}

std::string words(const json& value) {
    return value.get<std::string>();
}

void append_be16(std::string& out, size_t value) {
    out.push_back(static_cast<char>((value >> 8) & 0xFF));
    out.push_back(static_cast<char>(value & 0xFF));
}

std::string save_container(const std::vector<std::pair<int, std::string>>& chunks) {
    std::string out = "SAV1";
    out.push_back(1);
    out.push_back(static_cast<char>(chunks.size()));
    out.append(8, '\0');
    for (const auto& chunk : chunks) {
        append_be16(out, static_cast<size_t>(chunk.first));
        append_be16(out, chunk.second.size());
        out += chunk.second;
    }
    return out;
}

void camera_paths() {
    const json shot = camera::preview_camera_path(json::parse(
        R"({"fps":10,"duration_ms":1000,"lead_in_ms":200,"range":80,"seed":"00ff10"})"));
    check(number(shot.at("lead_frames")) == 2, "unexpected lead-in length");
    check(number(shot.at("body_frames")) == 8, "unexpected move length");
    check(shot.at("positions").size() == 10, "unexpected preview length");
    check(number(shot.at("positions").at(9)) == 70, "unexpected final position");
    check(words(shot.at("share_code")) == "AD9T-A", "unexpected share code");
    rejected(400, [] { camera::preview_camera_path(json::parse(R"({"duration_ms":100,"lead_in_ms":100})")); });
    rejected(400, [] { camera::preview_camera_path(json::parse(R"({"seed":"0g"})")); });

    const json edited = camera::preview_camera_path(json::parse(
        R"({"edits":[{"op":"insert","t":500,"value":5},{"op":"insert","t":100,"value":1},
                     {"op":"select","index":1},{"op":"select","index":9}],"dolly":[5,-2,4,-10]})"));
    check(edited.at("track").at("keys").size() == 2, "unexpected key count");
    check(number(edited.at("track").at("selected").at("t")) == 500, "unexpected selected key");
    check(number(edited.at("track").at("refused")) == 1, "unexpected refused edits");
    check(number(edited.at("dolly").at("offset")) == -3, "unexpected dolly offset");
    check(number(edited.at("dolly").at("furthest")) == 7, "unexpected dolly reach");
}

void crash_traces() {
    const json trace = camera::build_crash_trace(json::parse(
        R"({"crumbs":[{"name":"boot"},{"name":"match","children":[{"name":"load"},{"name":"spawn"}]}],
            "scopes":[{"op":"enter","name":"main"},{"op":"enter","name":"render"},{"op":"enter","name":"draw"},
                      {"op":"leave","name":"render"},{"op":"leave","name":"audio"}]})"));
    check(trace.at("crumbs").size() == 4, "unexpected breadcrumb rows");
    check(words(trace.at("crumbs").at(3).at("at")) == "1.1", "unexpected breadcrumb position");
    const json& frames = trace.at("scopes").at("frames");
    check(!frames.at(0).at("closed").get<bool>(), "outer scope closed early");
    check(frames.at(1).at("closed").get<bool>() && frames.at(2).at("closed").get<bool>(), "nested scope left open");
    check(number(trace.at("scopes").at("refused")) == 1, "unexpected refused scopes");
}

void telemetry_digests() {
    const json digest = camera::digest_telemetry(json::parse(
        R"({"frames":[16,17,18,40],"columns":2,
            "marks":[{"name":"b","s":2,"us":500000},{"name":"a","s":1}],
            "captures":[{"op":"begin","label":"one"},{"op":"add","value":10},{"op":"add","value":20},
                        {"op":"finish"},{"op":"note","text":"ok"},{"op":"add","value":1}]})"));
    check(number(digest.at("p50_ms")) == 20, "unexpected median bucket");
    check(number(digest.at("p95_ms")) == 50, "unexpected tail bucket");
    check(digest.at("sparkline").size() == 2, "unexpected sparkline width");
    check(number(digest.at("marks").at(0).at("ticks")) == 32768, "unexpected mark position");
    check(number(digest.at("marks").at(1).at("gap")) == 49152, "unexpected mark gap");
    const json& capture = digest.at("captures").at("list").at(0);
    check(number(capture.at("mean")) == 15 && capture.at("notes").size() == 1, "unexpected capture summary");
    check(number(digest.at("captures").at("refused")) == 1, "unexpected refused capture steps");
}

void save_indexes() {
    const std::string palette("\x00\x00\x01\x01\x00\x00", 6);
    const std::string pixels("\x01\x00\x01", 3);
    const std::string items("\x00\x00\x05\x00\x05\x03", 6);
    const json index = camera::index_save_container(save_container(
        {{0x0010, "level"}, {0x0010, "one"}, {0x0011, items}, {0x0020, palette}, {0x0021, pixels}, {0x0021, "\x02"}}));
    check(words(index.at("labels").at(0)) == "level", "unexpected first label");
    check(words(index.at("labels").at(1)) == "one", "unexpected second label");
    check(index.at("thumbnail").size() == 3, "unexpected thumbnail size");
    check(number(index.at("thumbnail").at(0)) == 65536, "unexpected thumbnail color");
    check(number(index.at("refused")) == 1, "unexpected refused chunks");
    rejected(400, [] { camera::index_save_container("SAV2"); });
}

} // namespace

int main() {
    camera_paths();
    crash_traces();
    telemetry_digests();
    save_indexes();
    return 0;
}
