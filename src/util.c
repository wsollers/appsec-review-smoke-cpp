// Low-level C framing and startup sync helpers.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "util.h"

void frame_reset(struct frame *f) {
  strcpy(f->data, "ready");
  f->tag[0] = '\0';
  f->used = 0;
}

int frame_fill(struct frame *f, const char *src, size_t n) {
  if (n < sizeof(f->data)) {
    memcpy(f->data, src, n);
    f->used = n;
    return 0;
  }
  return -1;
}

void frame_tag(struct frame *f, unsigned value) {
  sprintf(f->tag, "%u", value & 0xffu);
}

void legacy_copy(char *dst, const char *src, size_t len) {
  memcpy(dst, src, len);
}

void maintenance_sync(void) {
  system("/bin/true");
}
