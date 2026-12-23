#include "studio.h"

#include <cstring>
#include <string>
#include <sys/socket.h>

#include "codec.h"
#include "leases.h"
#include "meter.h"
#include "overlay.h"
#include "protocol.h"
#include "staging.h"
#include "timeline.h"

namespace {

struct StudioVerb {
  const char *name;
  bool (*run)(const char *arg, std::string *out);
};

const StudioVerb kStudioVerbs[] = {
    {"CAPTION", render_caption},   {"LAYERS", run_layer_script},
    {"CUE", locate_cue},           {"MARK", snap_mark},
    {"TRACK", run_track_script},   {"LEVEL", read_level},
    {"WINDOW", run_window_script}, {"NOTICES", run_notice_script},
    {"PACK", pack_tile_row},       {"STAGE", run_stage_script},
    {"LEASES", run_lease_script},
};

void trim_line_end(char *text) {
  size_t n = strlen(text);
  while (n > 0 && (text[n - 1] == '\n' || text[n - 1] == '\r')) {
    text[--n] = '\0';
  }
}

}  // namespace

int handle_studio_request(const char *verb, char *arg, int sock) {
  for (const StudioVerb &entry : kStudioVerbs) {
    if (strcmp(verb, entry.name) != 0) {
      continue;
    }
    std::string out;
    trim_line_end(arg);
    if (!entry.run(arg, &out)) {
      return 400;
    }
    out.push_back('\n');
    send(sock, out.data(), out.size(), 0);
    return 200;
  }
  return 400;
}
