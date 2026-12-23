#include "script.h"

#include <cstdlib>
#include <cstring>

bool next_script_op(const char **cursor, ScriptOp *op) {
  const char *p = *cursor;
  while (*p == ';' || *p == ' ') {
    ++p;
  }
  if (*p == '\0') {
    *cursor = p;
    return false;
  }
  size_t len = strcspn(p, ";");
  std::string_view text(p, len);
  size_t colon = text.find(':');
  op->name = text.substr(0, colon);
  op->arg = colon == std::string_view::npos ? std::string_view() : text.substr(colon + 1);
  op->value = colon == std::string_view::npos ? 0 : strtol(p + colon + 1, nullptr, 10);
  *cursor = p + len;
  return true;
}

bool read_bounded_int(const char **cursor, int low, int high, int *out) {
  char *end = nullptr;
  long value = strtol(*cursor, &end, 10);
  if (end == *cursor || value < low || value > high) {
    return false;
  }
  *cursor = end;
  *out = (int)value;
  return true;
}

bool skip_char(const char **cursor, char expected) {
  if (**cursor != expected) {
    return false;
  }
  ++*cursor;
  return true;
}
