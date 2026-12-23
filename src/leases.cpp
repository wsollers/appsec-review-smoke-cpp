#include "leases.h"

#include <utility>

#include "script.h"

namespace {

constexpr int kMaxLeases = 8;
constexpr long kMaxLeaseTtl = 600;

struct TileLease {
  int id;
  long ttl;
  int uses;
};

class LeaseTable {
 public:
  LeaseTable() = default;
  ~LeaseTable();

  LeaseTable(const LeaseTable &) = delete;
  LeaseTable &operator=(const LeaseTable &) = delete;

  bool open(long ttl);
  bool close(long id);
  bool tick(long seconds);
  bool back();
  int live() const;
  int current_id() const { return current_ != nullptr ? current_->id : 0; }

 private:
  TileLease *slots_[kMaxLeases] = {};
  TileLease *current_ = nullptr;
  TileLease *previous_ = nullptr;
  int next_id_ = 1;
};

LeaseTable::~LeaseTable() {
  for (TileLease *lease : slots_) {
    delete lease;
  }
}

bool LeaseTable::open(long ttl) {
  if (ttl < 1 || ttl > kMaxLeaseTtl) {
    return false;
  }
  for (TileLease *&slot : slots_) {
    if (slot == nullptr) {
      slot = new TileLease{next_id_++, ttl, 1};
      previous_ = current_;
      current_ = slot;
      return true;
    }
  }
  return false;
}

bool LeaseTable::close(long id) {
  for (TileLease *&slot : slots_) {
    if (slot == nullptr || slot->id != id) {
      continue;
    }
    if (slot == current_) {
      current_ = previous_;
      previous_ = nullptr;
    } else if (slot == previous_) {
      previous_ = nullptr;
    }
    delete slot;
    slot = nullptr;
    return true;
  }
  return false;
}

bool LeaseTable::tick(long seconds) {
  if (seconds < 1 || seconds > kMaxLeaseTtl) {
    return false;
  }
  for (TileLease *&slot : slots_) {
    if (slot == nullptr || slot == current_) {
      continue;
    }
    slot->ttl -= seconds;
    if (slot->ttl <= 0) {
      delete slot;
      slot = nullptr;
    }
  }
  return true;
}

bool LeaseTable::back() {
  if (previous_ == nullptr) {
    return false;
  }
  std::swap(current_, previous_);
  ++current_->uses;
  return true;
}

int LeaseTable::live() const {
  int count = 0;
  for (const TileLease *lease : slots_) {
    count += lease != nullptr ? 1 : 0;
  }
  return count;
}

}  // namespace

bool run_lease_script(const char *script, std::string *out) {
  LeaseTable table;
  int refused = 0;
  ScriptOp op;
  while (next_script_op(&script, &op)) {
    bool ok = false;
    if (op.name == "open") {
      ok = table.open(op.value);
    } else if (op.name == "close") {
      ok = table.close(op.value);
    } else if (op.name == "tick") {
      ok = table.tick(op.value);
    } else if (op.name == "back") {
      ok = table.back();
    }
    refused += ok ? 0 : 1;
  }
  *out = "live=" + std::to_string(table.live()) + " current=" + std::to_string(table.current_id()) +
         " refused=" + std::to_string(refused);
  return true;
}
