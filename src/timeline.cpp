#include "timeline.h"

#include "script.h"

namespace {

constexpr int kTicksPerSecond = 90000;
constexpr int kTicksPerMs = kTicksPerSecond / 1000;
constexpr int kMaxCueMs = 3600000;
constexpr int kMaxLeadMs = 5000;
constexpr int kMaxMark = 0x3fffffff;
constexpr int kMarkGrid = 8;
constexpr int kMaxTrackKeys = 32;

struct CueRate {
  int fps;
  int speed;
  int subframes;
};

struct CueClock {
  int origin;
  int step;
};

bool parse_cue_rate(const char **cursor, CueRate *rate) {
  return read_bounded_int(cursor, 1, 240, &rate->fps) && skip_char(cursor, ',') &&
         read_bounded_int(cursor, 25, 400, &rate->speed) && skip_char(cursor, ',') &&
         read_bounded_int(cursor, 1, 64, &rate->subframes);
}

CueClock make_cue_clock(const CueRate &rate, int lead_ms) {
  CueClock clock;
  clock.origin = lead_ms * kTicksPerMs;
  clock.step = kTicksPerSecond / rate.fps * 100 / rate.speed / rate.subframes;
  return clock;
}

int cue_slot(const CueClock &clock, int ticks) {
  if (ticks <= clock.origin) {
    return 0;
  }
  return (ticks - clock.origin) / clock.step;
}

int snap_up(int tick) {
  if (tick % kMarkGrid == 0) {
    return tick;
  }
  return (tick + kMarkGrid - 1) / kMarkGrid * kMarkGrid;
}

int snap_down(int tick) {
  return tick - tick % kMarkGrid;
}

enum TrackPhase : unsigned {
  kTrackIdle = 1u,
  kTrackOpen = 2u,
  kTrackHeld = 4u,
};

struct TrackData {
  long keys[kMaxTrackKeys];
  int count;
  long hold;
};

struct TrackEdit {
  TrackData *track;
  unsigned phase;
  int saved;
};

bool track_open(TrackEdit *edit, long) {
  edit->track = new TrackData();
  edit->phase = kTrackOpen;
  return true;
}

bool track_key(TrackEdit *edit, long at) {
  TrackData *track = edit->track;
  if (track->count == kMaxTrackKeys || (track->count > 0 && at <= track->keys[track->count - 1])) {
    return false;
  }
  track->keys[track->count++] = at;
  return true;
}

bool track_hold(TrackEdit *edit, long at) {
  edit->track->hold = at;
  edit->phase = kTrackHeld;
  return true;
}

bool track_resume(TrackEdit *edit, long) {
  edit->phase = kTrackOpen;
  return true;
}

bool track_trim(TrackEdit *edit, long at) {
  if (at < 0) {
    return false;
  }
  while (edit->track->count > 0 && edit->track->keys[edit->track->count - 1] > at) {
    --edit->track->count;
  }
  return true;
}

bool track_close(TrackEdit *edit, long) {
  edit->saved += edit->track->count;
  delete edit->track;
  edit->track = nullptr;
  edit->phase = kTrackIdle;
  return true;
}

struct TrackOp {
  std::string_view name;
  unsigned phases;
  bool (*run)(TrackEdit *edit, long value);
};

const TrackOp kTrackOps[] = {
    {"open", kTrackIdle, track_open},
    {"key", kTrackOpen, track_key},
    {"hold", kTrackOpen, track_hold},
    {"resume", kTrackHeld, track_resume},
    {"trim", kTrackOpen | kTrackHeld, track_trim},
    {"close", kTrackOpen | kTrackHeld, track_close},
};

bool run_track_op(TrackEdit *edit, const ScriptOp &op) {
  for (const TrackOp &entry : kTrackOps) {
    if (op.name == entry.name) {
      return (entry.phases & edit->phase) != 0 && entry.run(edit, op.value);
    }
  }
  return false;
}

}  // namespace

bool locate_cue(const char *spec, std::string *out) {
  CueRate rate;
  int lead_ms = 0;
  int at_ms = 0;
  if (!parse_cue_rate(&spec, &rate)) {
    return false;
  }
  if (skip_char(&spec, '+') && !read_bounded_int(&spec, 0, kMaxLeadMs, &lead_ms)) {
    return false;
  }
  if (!skip_char(&spec, '@') || !read_bounded_int(&spec, 0, kMaxCueMs, &at_ms)) {
    return false;
  }
  CueClock clock = make_cue_clock(rate, lead_ms);
  int slot = cue_slot(clock, at_ms * kTicksPerMs);
  *out = "frame=" + std::to_string(slot / rate.subframes) + " sub=" + std::to_string(slot % rate.subframes);
  return true;
}

bool snap_mark(const char *spec, std::string *out) {
  int start = 0;
  int length = 0;
  if (!read_bounded_int(&spec, 0, kMaxMark, &start) || !skip_char(&spec, '+') ||
      !read_bounded_int(&spec, 1, kMaxMark, &length)) {
    return false;
  }
  int first = snap_down(start);
  int last = snap_up(start + length);
  *out = "first=" + std::to_string(first) + " last=" + std::to_string(last);
  return true;
}

bool run_track_script(const char *script, std::string *out) {
  TrackEdit edit{nullptr, kTrackIdle, 0};
  int refused = 0;
  ScriptOp op;
  while (next_script_op(&script, &op)) {
    refused += run_track_op(&edit, op) ? 0 : 1;
  }
  bool open = edit.track != nullptr;
  delete edit.track;
  *out = "saved=" + std::to_string(edit.saved) + " open=" + (open ? "yes" : "no") +
         " refused=" + std::to_string(refused);
  return true;
}
