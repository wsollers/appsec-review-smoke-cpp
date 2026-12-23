#include "camera_path.hpp"
#include "crash_trace.hpp"
#include "game_services.hpp"
#include "media.hpp"
#include "save_index.hpp"
#include "telemetry_digest.hpp"
#include <string>

using camera::json;
using camera::Problem;
using httplib::Request;
using httplib::Response;

namespace {

void check_subject(const Request& req, const camera::SubjectResolver& require_subject) {
    if (req.has_header("Authorization")) require_subject(req);
}

json parse_json_object(const Request& req) {
    if (req.get_header_value_count("Content-Type") != 1)
        throw Problem(415, "expected application/json");
    const auto ct = req.get_header_value("Content-Type");
    if (ct != "application/json" && ct.rfind("application/json;", 0) != 0)
        throw Problem(415, "expected application/json");
    json body;
    try {
        body = json::parse(req.body);
    } catch (const json::parse_error&) {
        throw Problem(400, "invalid json payload");
    }
    if (!body.is_object()) throw Problem(400, "expected json object");
    return body;
}

void reply_json(Response& res, const json& body) {
    res.status = 200;
    res.set_content(body.dump(), "application/json");
}

} // namespace

namespace camera {

void register_studio_routes(httplib::Server& server, SubjectResolver require_subject) {
    server.Post("/api/camera/path", [require_subject](const Request& req, Response& res) {
        check_subject(req, require_subject);
        reply_json(res, preview_camera_path(parse_json_object(req)));
    });

    server.Post("/api/crashes/trace", [require_subject](const Request& req, Response& res) {
        check_subject(req, require_subject);
        reply_json(res, build_crash_trace(parse_json_object(req)));
    });

    server.Post("/api/telemetry/digest", [require_subject](const Request& req, Response& res) {
        check_subject(req, require_subject);
        reply_json(res, digest_telemetry(parse_json_object(req)));
    });

    server.Post(R"(/api/saves/([A-Za-z0-9_-]{1,32})/index)",
                [require_subject](const Request& req, Response& res) {
        check_subject(req, require_subject);
        if (req.get_header_value_count("Content-Type") != 1 ||
            req.get_header_value("Content-Type") != "application/octet-stream") {
            throw Problem(415, "expected application/octet-stream");
        }
        reply_json(res, index_save_container(req.body));
    });
}

} // namespace camera
