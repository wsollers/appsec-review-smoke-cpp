#include "overlay.h"

#include <cstdlib>
#include <cstring>

#include "script.h"

namespace {

constexpr int kMinCaptionCols = 8;
constexpr int kMaxCaptionCols = 80;
constexpr int kMaxCaptionRows = 24;
constexpr int kMaxLayers = 8;

const short kGlyphAdvance[2][95] = {
    {278, 278, 355, 556, 556, 889, 667, 191, 333, 333, 389, 584, 278, 333, 278, 278,
     556, 556, 556, 556, 556, 556, 556, 556, 556, 556, 278, 278, 584, 584, 584, 556,
     1015, 667, 667, 722, 722, 667, 611, 778, 722, 278, 500, 667, 556, 833, 722, 778,
     667, 778, 722, 667, 611, 722, 667, 944, 667, 667, 611, 278, 278, 278, 469, 556,
     333, 556, 556, 500, 556, 556, 278, 556, 556, 222, 222, 500, 222, 833, 556, 556,
     556, 556, 333, 500, 278, 556, 500, 722, 500, 500, 500, 334, 260, 334, 584},
    {278, 333, 474, 556, 556, 889, 722, 238, 333, 333, 389, 584, 278, 333, 278, 278,
     556, 556, 556, 556, 556, 556, 556, 556, 556, 556, 333, 333, 584, 584, 584, 611,
     975, 722, 722, 722, 722, 667, 611, 778, 722, 278, 556, 722, 611, 833, 722, 778,
     667, 778, 722, 667, 611, 722, 667, 944, 667, 667, 611, 333, 278, 333, 584, 556,
     333, 556, 611, 556, 611, 556, 333, 611, 611, 278, 278, 556, 278, 889, 611, 611,
     611, 611, 389, 556, 333, 611, 556, 778, 556, 556, 500, 389, 280, 389, 584},
};

struct CaptionWord {
  const char *text;
  int len;
  bool line_break;
};

struct CaptionCanvas {
  char *cells;
  int cols;
  int rows;
  int row;
  int col;
};

std::string fold_caption(const char *text) {
  std::string folded;
  for (; *text != '\0'; ++text) {
    unsigned char c = (unsigned char)*text;
    if (c == '\t' || c == '\r') {
      folded.push_back(' ');
    } else if (c == '\n' || (c >= 0x20 && c <= 0x7e)) {
      folded.push_back((char)c);
    } else {
      folded.push_back('?');
    }
  }
  return folded;
}

bool next_word(const char **cursor, CaptionWord *word) {
  const char *p = *cursor;
  word->line_break = false;
  while (*p == ' ' || *p == '\n') {
    word->line_break = word->line_break || *p == '\n';
    ++p;
  }
  word->text = p;
  while (*p != '\0' && *p != ' ' && *p != '\n') {
    ++p;
  }
  word->len = (int)(p - word->text);
  *cursor = p;
  return word->len > 0;
}

int glyph_advance(char c, int weight) {
  if (weight < 0 || weight > 1) {
    weight = 0;
  }
  return kGlyphAdvance[weight][(unsigned char)c - 0x20];
}

int word_advance(const CaptionWord &word, int weight) {
  int total = 0;
  for (int i = 0; i < word.len; ++i) {
    total += glyph_advance(word.text[i], weight);
  }
  return total;
}

int widest_word(const char *text, int weight) {
  int widest = 0;
  CaptionWord word;
  while (next_word(&text, &word)) {
    int width = word_advance(word, weight);
    widest = width > widest ? width : widest;
  }
  return widest;
}

int measure_rows(const char *text, int cols) {
  int rows = 1;
  int col = 0;
  CaptionWord word;
  while (next_word(&text, &word)) {
    if (col > 0) {
      if (word.line_break || col + 1 + word.len > cols) {
        ++rows;
        col = 0;
      } else {
        ++col;
      }
    }
    rows += (word.len - 1) / cols;
    col += (word.len - 1) % cols + 1;
  }
  return rows;
}

void canvas_put(CaptionCanvas *canvas, char c) {
  if (canvas->col >= canvas->cols) {
    return;
  }
  canvas->cells[canvas->row * canvas->cols + canvas->col] = c;
  ++canvas->col;
}

void put_run(CaptionCanvas *canvas, const char *text, int len) {
  for (int i = 0; i < len; ++i) {
    canvas_put(canvas, text[i]);
  }
}

void next_row(CaptionCanvas *canvas) {
  ++canvas->row;
  canvas->col = 0;
}

void draw_word(CaptionCanvas *canvas, const CaptionWord &word) {
  if (canvas->col > 0) {
    if (word.line_break || canvas->col + 1 + word.len > canvas->cols) {
      next_row(canvas);
    } else {
      put_run(canvas, " ", 1);
    }
  }
  const char *text = word.text;
  int left = word.len;
  while (left > canvas->cols) {
    put_run(canvas, text, canvas->cols - 1);
    put_run(canvas, "-", 1);
    next_row(canvas);
    text += canvas->cols - 1;
    left -= canvas->cols - 1;
  }
  put_run(canvas, text, left);
}

void append_rows(const CaptionCanvas &canvas, std::string *out) {
  for (int row = 0; row < canvas.rows; ++row) {
    const char *start = canvas.cells + (size_t)row * (size_t)canvas.cols;
    int used = canvas.cols;
    while (used > 0 && start[used - 1] == ' ') {
      --used;
    }
    out->push_back('\n');
    out->append(start, (size_t)used);
  }
}

class LayerStack {
 public:
  bool push(long opacity);
  bool pop();
  bool hide(long index);
  bool show(long index);
  bool fade(long percent);
  int depth() const { return depth_; }
  int coverage() const;

 private:
  struct Layer {
    int opacity;
    bool visible;
  };

  int visible_count() const;
  void select_active();

  Layer layers_[kMaxLayers] = {};
  Layer *active_ = nullptr;
  int depth_ = 0;
};

int LayerStack::visible_count() const {
  int count = 0;
  for (int i = 0; i < depth_; ++i) {
    count += layers_[i].visible ? 1 : 0;
  }
  return count;
}

void LayerStack::select_active() {
  active_ = nullptr;
  for (int i = 0; i < depth_; ++i) {
    if (layers_[i].visible) {
      active_ = &layers_[i];
    }
  }
}

bool LayerStack::push(long opacity) {
  if (depth_ == kMaxLayers || opacity < 0 || opacity > 100) {
    return false;
  }
  layers_[depth_].opacity = (int)opacity;
  layers_[depth_].visible = true;
  ++depth_;
  select_active();
  return true;
}

bool LayerStack::pop() {
  if (depth_ == 0) {
    return false;
  }
  --depth_;
  select_active();
  return true;
}

bool LayerStack::hide(long index) {
  if (index < 0 || index >= depth_ || !layers_[index].visible || visible_count() < 2) {
    return false;
  }
  layers_[index].visible = false;
  select_active();
  return true;
}

bool LayerStack::show(long index) {
  if (index < 0 || index >= depth_ || layers_[index].visible) {
    return false;
  }
  layers_[index].visible = true;
  select_active();
  return true;
}

bool LayerStack::fade(long percent) {
  if (depth_ == 0 || percent < 0 || percent > 100) {
    return false;
  }
  active_->opacity = active_->opacity * (int)percent / 100;
  return true;
}

int LayerStack::coverage() const {
  int clear = 10000;
  for (int i = 0; i < depth_; ++i) {
    if (layers_[i].visible) {
      clear = clear * (100 - layers_[i].opacity) / 100;
    }
  }
  return (10000 - clear) / 100;
}

}  // namespace

bool render_caption(const char *spec, std::string *out) {
  int cols = 0;
  if (!read_bounded_int(&spec, kMinCaptionCols, kMaxCaptionCols, &cols)) {
    return false;
  }
  int weight = skip_char(&spec, 'b') ? 1 : 0;
  if (!skip_char(&spec, ':')) {
    return false;
  }
  std::string text = fold_caption(spec);
  int rows = measure_rows(text.c_str(), cols);
  if (rows > kMaxCaptionRows) {
    return false;
  }
  size_t area = (size_t)rows * (size_t)cols;
  CaptionCanvas canvas{(char *)malloc(area), cols, rows, 0, 0};
  if (canvas.cells == nullptr) {
    return false;
  }
  memset(canvas.cells, ' ', area);
  const char *cursor = text.c_str();
  CaptionWord word;
  while (next_word(&cursor, &word)) {
    draw_word(&canvas, word);
  }
  *out = "rows=" + std::to_string(rows) + " min=" + std::to_string(widest_word(text.c_str(), weight));
  append_rows(canvas, out);
  free(canvas.cells);
  return true;
}

bool run_layer_script(const char *script, std::string *out) {
  LayerStack stack;
  int refused = 0;
  ScriptOp op;
  while (next_script_op(&script, &op)) {
    bool ok = false;
    if (op.name == "push") {
      ok = stack.push(op.value);
    } else if (op.name == "pop") {
      ok = stack.pop();
    } else if (op.name == "hide") {
      ok = stack.hide(op.value);
    } else if (op.name == "show") {
      ok = stack.show(op.value);
    } else if (op.name == "fade") {
      ok = stack.fade(op.value);
    }
    refused += ok ? 0 : 1;
  }
  *out = "layers=" + std::to_string(stack.depth()) + " cover=" + std::to_string(stack.coverage()) +
         " refused=" + std::to_string(refused);
  return true;
}
