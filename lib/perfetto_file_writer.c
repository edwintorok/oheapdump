/*
 * Copyright (C) 2022 The Android Open Source Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <assert.h>
#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <sys/fcntl.h>
#include <sys/mman.h>
#include <unistd.h>

#include "perfetto_file_writer.h"

static int GrowOrTruncate(struct PerfettoStreamWriter *const w, size_t const size) {
  ptrdiff_t const offset = w->write_ptr - w->begin;
  struct PerfettoStreamWriterImpl *const impl = w->impl;
  if (impl->err)
    return -1;
  do {
    if (impl->len && munmap(impl->mapping, impl->len) < 0)
      break;
    impl->len = w->write_ptr - w->begin + size;
    if (ftruncate(impl->fd, impl->len) < 0)
      break;
    impl->mapping =
        mmap(NULL, impl->len, PROT_READ | PROT_WRITE, MAP_SHARED, impl->fd, 0);
    if (MAP_FAILED == impl->mapping)
      break;
    w->begin = w->impl->mapping;
    w->end = w->begin + w->impl->len;
    w->write_ptr = w->begin + offset;
    return 0;
  } while (0);
  impl->err = errno;
  return -1;
}

void PerfettoStreamWriterNewChunk(struct PerfettoStreamWriter *w) {
  if (GrowOrTruncate(w, 65536) < 0)
      return;
  assert(w->end - w->write_ptr > 0);
}

void PerfettoStreamWriterAppendBytesSlowpath(struct PerfettoStreamWriter *w,
                                             const uint8_t *src, size_t size) {
  if (GrowOrTruncate(w, size) < 0)
    return;
  assert(w->end - w->write_ptr >= size);
  memcpy(w->write_ptr, src, size);
  w->write_ptr += size;
}

void PerfettoStreamWriterReserveBytesSlowpath(struct PerfettoStreamWriter *w,
                                              size_t size) {
  if (GrowOrTruncate(w, size) < 0)
    return;
  assert(w->end - w->write_ptr >= size);
  w->write_ptr += size;
}

uint8_t *PerfettoStreamWriterAnnotatePatch(struct PerfettoStreamWriter *writer,
                                           uint8_t *patch_addr) {
  return patch_addr;
}

void PerfettoStreamWriterInit(struct PerfettoStreamWriter w[const 1],
                              struct PerfettoStreamWriterImpl impl[const 1], int const fd) {
  memset(w, 0, sizeof(*w));
  memset(impl, 0, sizeof(*impl));
  impl->fd = fd;
  w->impl = impl;
  PerfettoStreamWriterNewChunk(w);
}

void PerfettoStreamWriterUpdateWritePtr(struct PerfettoStreamWriter *w) {
  if (GrowOrTruncate(w, 0) < 0)
    return;
}
