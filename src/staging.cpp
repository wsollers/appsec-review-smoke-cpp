#include "staging.h"

#include <cstring>

#include "script.h"

namespace {

constexpr long kMaxStageBytes = 512;

class BlockStager {
 public:
  BlockStager() = default;
  ~BlockStager() { delete[] block_; }

  BlockStager(const BlockStager &) = delete;
  BlockStager &operator=(const BlockStager &) = delete;

  bool open(long size);
  bool append(std::string_view text);
  bool rewind(long count);
  bool seal(std::string *out);
  size_t room() const { return room_; }

 private:
  char *block_ = nullptr;
  char *cursor_ = nullptr;
  size_t room_ = 0;
  bool sealed_ = true;
};

bool BlockStager::open(long size) {
  if (!sealed_ || size < 1 || size > kMaxStageBytes) {
    return false;
  }
  block_ = new char[(size_t)size];
  cursor_ = block_;
  room_ = (size_t)size;
  sealed_ = false;
  return true;
}

bool BlockStager::append(std::string_view text) {
  if (text.empty() || text.size() > room_) {
    return false;
  }
  memcpy(cursor_, text.data(), text.size());
  cursor_ += text.size();
  room_ -= text.size();
  return true;
}

bool BlockStager::rewind(long count) {
  if (sealed_ || count < 1 || count > cursor_ - block_) {
    return false;
  }
  cursor_ -= count;
  room_ += (size_t)count;
  return true;
}

bool BlockStager::seal(std::string *out) {
  if (sealed_) {
    return false;
  }
  out->push_back('\n');
  out->append(block_, (size_t)(cursor_ - block_));
  delete[] block_;
  block_ = nullptr;
  room_ = 0;
  sealed_ = true;
  return true;
}

}  // namespace

bool run_stage_script(const char *script, std::string *out) {
  BlockStager stager;
  std::string sealed;
  int refused = 0;
  ScriptOp op;
  while (next_script_op(&script, &op)) {
    bool ok = false;
    if (op.name == "open") {
      ok = stager.open(op.value);
    } else if (op.name == "put") {
      ok = stager.append(op.arg);
    } else if (op.name == "back") {
      ok = stager.rewind(op.value);
    } else if (op.name == "seal") {
      ok = stager.seal(&sealed);
    }
    refused += ok ? 0 : 1;
  }
  *out = "room=" + std::to_string(stager.room()) + " refused=" + std::to_string(refused) + sealed;
  return true;
}
