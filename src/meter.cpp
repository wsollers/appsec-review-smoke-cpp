#include "meter.h"

#include "script.h"

namespace {

constexpr int kFullLevel = 1000;
constexpr int kMaxHeadroom = 200;
constexpr int kDefaultHeadroom = 60;
constexpr int kCurveSteps = 64;
constexpr int kFracSteps = 16;
constexpr int kMaxWindow = 64;
constexpr long kMaxSample = (1L << 25) - 1;

const int kLevelCurve[kCurveSteps + 1] = {
    0, 32, 45, 55, 64, 71, 78, 84, 90, 96, 101, 106, 110,
    115, 119, 123, 128, 131, 135, 139, 143, 146, 150, 153, 156, 159,
    163, 166, 169, 172, 175, 177, 180, 183, 186, 189, 191, 194, 196,
    199, 202, 204, 207, 209, 211, 214, 216, 219, 221, 223, 225, 228,
    230, 232, 234, 236, 239, 241, 243, 245, 247, 249, 251, 253, 255,
};

int curve_value(int step, int frac) {
  if (step < 0 || frac < 0) {
    return kLevelCurve[0];
  }
  return kLevelCurve[step] + (kLevelCurve[step + 1] - kLevelCurve[step]) * frac / kFracSteps;
}

int curve_position(int level, int headroom) {
  return level * kCurveSteps * kFracSteps / (kFullLevel + headroom);
}

class LevelWindow {
 public:
  void push(int sample);
  bool resize(long size);
  void clear();
  int count() const { return count_; }
  int mean() const { return count_ == 0 ? 0 : sum_ / count_; }

 private:
  void drop_oldest();

  int ring_[kMaxWindow] = {};
  int size_ = 16;
  int start_ = 0;
  int count_ = 0;
  int sum_ = 0;
};

void LevelWindow::drop_oldest() {
  sum_ -= ring_[start_];
  start_ = (start_ + 1) % kMaxWindow;
  --count_;
}

void LevelWindow::push(int sample) {
  if (count_ == size_) {
    drop_oldest();
  }
  ring_[(start_ + count_) % kMaxWindow] = sample;
  ++count_;
  sum_ += sample;
}

bool LevelWindow::resize(long size) {
  if (size < 1 || size > kMaxWindow) {
    return false;
  }
  size_ = (int)size;
  while (count_ > size_) {
    drop_oldest();
  }
  return true;
}

void LevelWindow::clear() {
  start_ = 0;
  count_ = 0;
  sum_ = 0;
}

bool push_sample(LevelWindow *window, long sample) {
  if (sample < 0 || sample > kMaxSample) {
    return false;
  }
  window->push((int)sample);
  return true;
}

}  // namespace

bool read_level(const char *spec, std::string *out) {
  int level = 0;
  int headroom = kDefaultHeadroom;
  if (!read_bounded_int(&spec, 0, kFullLevel, &level)) {
    return false;
  }
  if (skip_char(&spec, '/') && !read_bounded_int(&spec, 0, kMaxHeadroom, &headroom)) {
    return false;
  }
  int position = curve_position(level, headroom);
  *out = "bar=" + std::to_string(curve_value(position / kFracSteps, position % kFracSteps));
  return true;
}

bool run_window_script(const char *script, std::string *out) {
  LevelWindow window;
  int refused = 0;
  ScriptOp op;
  while (next_script_op(&script, &op)) {
    bool ok = false;
    if (op.name == "s") {
      ok = push_sample(&window, op.value);
    } else if (op.name == "size") {
      ok = window.resize(op.value);
    } else if (op.name == "clear") {
      window.clear();
      ok = true;
    }
    refused += ok ? 0 : 1;
  }
  *out = "count=" + std::to_string(window.count()) + " mean=" + std::to_string(window.mean()) +
         " refused=" + std::to_string(refused);
  return true;
}
