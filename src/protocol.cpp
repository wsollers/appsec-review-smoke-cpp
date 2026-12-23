// Binary frame assembly, trailer trimming, and wire header serialization.
#include "protocol.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <zlib.h>

#include "script.h"

StreamAssembler::StreamAssembler()
    : buf_(nullptr), cap_(0), len_(0), checksum_slot_(nullptr) {}

StreamAssembler::~StreamAssembler() {
  free(buf_);
}

bool StreamAssembler::begin_frame(uint32_t stream_id) {
  free(buf_);
  cap_ = 128;
  buf_ = (unsigned char *)malloc(cap_);
  if (buf_ == nullptr) {
    cap_ = 0;
    len_ = 0;
    checksum_slot_ = nullptr;
    return false;
  }
  buf_[0] = (unsigned char)((stream_id >> 24) & 0xffu);
  buf_[1] = (unsigned char)((stream_id >> 16) & 0xffu);
  buf_[2] = (unsigned char)((stream_id >> 8) & 0xffu);
  buf_[3] = (unsigned char)(stream_id & 0xffu);
  memset(buf_ + 4, 0, 4);
  checksum_slot_ = buf_ + 4;
  len_ = 8;
  return true;
}

bool StreamAssembler::append_segment(const unsigned char *seg, size_t seg_len) {
  if (buf_ == nullptr || seg == nullptr || seg_len > 2048) {
    return false;
  }
  if (len_ + seg_len > cap_) {
    size_t next_cap = cap_ * 2 + seg_len;
    unsigned char *grown = (unsigned char *)realloc(buf_, next_cap);
    if (grown == nullptr) {
      return false;
    }
    buf_ = grown;
    cap_ = next_cap;
  }
  memcpy(buf_ + len_, seg, seg_len);
  len_ += seg_len;
  return true;
}

uint32_t StreamAssembler::finalize_frame() {
  if (buf_ == nullptr || checksum_slot_ == nullptr || len_ < 8) {
    return 0;
  }
  uLong crc = crc32(0L, Z_NULL, 0);
  if (len_ > 8) {
    crc = crc32(crc, buf_ + 8, (uInt)(len_ - 8));
  }
  uint32_t val = (uint32_t)crc;
  checksum_slot_[0] = (unsigned char)((val >> 24) & 0xffu);
  checksum_slot_[1] = (unsigned char)((val >> 16) & 0xffu);
  checksum_slot_[2] = (unsigned char)((val >> 8) & 0xffu);
  checksum_slot_[3] = (unsigned char)(val & 0xffu);
  return val;
}

int strip_frame_padding(const unsigned char *frame, size_t frame_len,
                        unsigned char *out, size_t out_cap) {
  if (frame == nullptr || out == nullptr || frame_len < 16 || frame_len > out_cap) {
    return -1;
  }
  size_t pad_len = (size_t)frame[frame_len - 1];
  size_t body_len = frame_len - 16 - pad_len;
  memcpy(out, frame + 16, body_len);
  return (int)body_len;
}

size_t format_wire_headers(const char *raw_list, char *out, size_t out_cap) {
  if (raw_list == nullptr || out == nullptr || out_cap == 0) {
    return 0;
  }
  out[0] = '\0';
  size_t off = 0;
  const char *p = raw_list;
  while (*p != '\0' && off < out_cap) {
    const char *sep = strchr(p, '|');
    size_t tok_len = sep != nullptr ? (size_t)(sep - p) : strlen(p);
    size_t rem = out_cap - off;
    int written = snprintf(out + off, rem, "X-Hop: %.*s\r\n", (int)tok_len, p);
    if (written < 0 || (size_t)written >= rem) {
      out[out_cap - 1] = '\0';
      off = out_cap - 1;
      break;
    }
    off += (size_t)written;
    if (sep == nullptr) {
      break;
    }
    p = sep + 1;
  }
  return off;
}

namespace {

constexpr int kMaxNotices = 16;
constexpr size_t kNoticeBytes = 256;

class NoticeQueue {
 public:
  NoticeQueue() : bytes_(new char[kNoticeBytes]) {}
  ~NoticeQueue() { delete[] bytes_; }

  NoticeQueue(const NoticeQueue &) = delete;
  NoticeQueue &operator=(const NoticeQueue &) = delete;

  bool add(std::string_view text);
  bool cancel(long index);
  bool take(std::string *out);
  int count() const { return count_; }
  size_t pending_bytes() const { return pending_; }

 private:
  struct Slot {
    size_t offset;
    size_t len;
  };

  char *bytes_;
  Slot slots_[kMaxNotices] = {};
  int count_ = 0;
  size_t pending_ = 0;
};

bool NoticeQueue::add(std::string_view text) {
  if (text.empty() || count_ == kMaxNotices || text.size() > kNoticeBytes - pending_) {
    return false;
  }
  size_t offset = count_ == 0 ? 0 : slots_[count_ - 1].offset + slots_[count_ - 1].len;
  memcpy(bytes_ + offset, text.data(), text.size());
  slots_[count_++] = {offset, text.size()};
  pending_ += text.size();
  return true;
}

bool NoticeQueue::cancel(long index) {
  if (index < 0 || index >= count_) {
    return false;
  }
  pending_ -= slots_[index].len;
  --count_;
  for (long i = index; i < count_; ++i) {
    slots_[i] = slots_[i + 1];
  }
  return true;
}

bool NoticeQueue::take(std::string *out) {
  if (count_ == 0) {
    return false;
  }
  out->push_back('\n');
  out->append(bytes_ + slots_[0].offset, slots_[0].len);
  cancel(0);
  if (count_ > 0) {
    size_t base = slots_[0].offset;
    size_t end = slots_[count_ - 1].offset + slots_[count_ - 1].len;
    memmove(bytes_, bytes_ + base, end - base);
    for (int i = 0; i < count_; ++i) {
      slots_[i].offset -= base;
    }
  }
  return true;
}

}  // namespace

bool run_notice_script(const char *script, std::string *out) {
  NoticeQueue queue;
  std::string sent;
  int refused = 0;
  ScriptOp op;
  while (next_script_op(&script, &op)) {
    bool ok = false;
    if (op.name == "add") {
      ok = queue.add(op.arg);
    } else if (op.name == "drop") {
      ok = queue.cancel(op.value);
    } else if (op.name == "next") {
      ok = queue.take(&sent);
    }
    refused += ok ? 0 : 1;
  }
  *out = "queued=" + std::to_string(queue.count()) + " bytes=" + std::to_string(queue.pending_bytes()) +
         " refused=" + std::to_string(refused) + sent;
  return true;
}
