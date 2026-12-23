#pragma once

#include <string_view>

struct ScriptOp {
  std::string_view name;
  std::string_view arg;
  long value;
};

bool next_script_op(const char **cursor, ScriptOp *op);
bool read_bounded_int(const char **cursor, int low, int high, int *out);
bool skip_char(const char **cursor, char expected);
