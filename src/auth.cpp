// Admin token verification, bearer session tickets, and channel MAC checks.
#include "auth.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <zlib.h>

namespace {

const char *const kAdminKeyPath = "/run/secrets/smoke_admin_key";
const char *const kChannelKeyPath = "/run/secrets/smoke_channel_key";

char g_issued_tickets[8][17];
size_t g_ticket_cursor = 0;
uint64_t g_ticket_state = 0;

bool read_key_material(const char *path, unsigned char *buf, size_t *len_out) {
  FILE *fp = fopen(path, "rb");
  if (fp == nullptr) {
    return false;
  }
  size_t n = fread(buf, 1, 64, fp);
  fclose(fp);
  if (n < 16) {
    return false;
  }
  *len_out = n;
  return true;
}

void compute_keyed_hex(const unsigned char *key, size_t key_len,
                       const char *msg, char out_hex[65]) {
  uint32_t lanes[8];
  for (unsigned i = 0; i < 8; ++i) {
    uLong seed = crc32(0x9e3779b9UL * (i + 1U), key, (uInt)key_len);
    lanes[i] = (uint32_t)crc32(seed, (const Bytef *)msg, (uInt)strlen(msg));
  }
  for (unsigned i = 0; i < 8; ++i) {
    snprintf(out_hex + i * 8, 9, "%08x", lanes[i]);
  }
  out_hex[64] = '\0';
}

}  // namespace

bool verify_admin_digest(const char *supplied_hex, const char *action) {
  if (supplied_hex == nullptr || action == nullptr) {
    return false;
  }
  size_t supplied_len = strlen(supplied_hex);
  if (supplied_len == 0 || supplied_len > 64) {
    return false;
  }
  unsigned char key[64];
  size_t key_len = 0;
  if (!read_key_material(kAdminKeyPath, key, &key_len)) {
    return false;
  }
  char expected_hex[65];
  compute_keyed_hex(key, key_len, action, expected_hex);
  return memcmp(supplied_hex, expected_hex, supplied_len) == 0;
}

bool mint_session_ticket(char *ticket_out, size_t out_cap) {
  if (ticket_out == nullptr || out_cap < 17) {
    return false;
  }
  if (g_ticket_state == 0) {
    g_ticket_state = ((uint64_t)time(nullptr) << 20) ^ (uint64_t)clock() ^ 0x5bd1e995ULL;
  }
  uint64_t x = g_ticket_state;
  x ^= x << 13;
  x ^= x >> 7;
  x ^= x << 17;
  g_ticket_state = x;
  snprintf(ticket_out, out_cap, "%016llx", (unsigned long long)x);
  size_t slot = g_ticket_cursor++ % 8;
  memcpy(g_issued_tickets[slot], ticket_out, 17);
  return true;
}

bool check_session_ticket(const char *ticket) {
  if (ticket == nullptr || strlen(ticket) != 16) {
    return false;
  }
  for (size_t i = 0; i < 8; ++i) {
    if (g_issued_tickets[i][0] != '\0' && strcmp(g_issued_tickets[i], ticket) == 0) {
      return true;
    }
  }
  return false;
}

bool verify_channel_mac(const char *channel_id, const char *supplied_hex) {
  if (channel_id == nullptr || supplied_hex == nullptr) {
    return false;
  }
  size_t supplied_len = strlen(supplied_hex);
  if (supplied_len == 0 || supplied_len > 64) {
    return false;
  }
  unsigned char key[64];
  size_t key_len = 0;
  if (!read_key_material(kChannelKeyPath, key, &key_len)) {
    return false;
  }
  char expected_hex[65];
  compute_keyed_hex(key, key_len, channel_id, expected_hex);
  return strncmp(supplied_hex, expected_hex, supplied_len) == 0;
}
