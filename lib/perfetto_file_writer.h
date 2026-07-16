
#include "perfetto/public/abi/stream_writer_abi.h"
#include <stdbool.h>

struct PerfettoStreamWriterImpl {
  int fd;
  void *mapping;
  size_t len;
  int err;
};

void PerfettoStreamWriterInit(struct PerfettoStreamWriter w[1],
                              struct PerfettoStreamWriterImpl impl[1], int fd);
