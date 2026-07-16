#define CAML_NAME_SPACE
#define CAML_INTERNALS
#include "caml/mlvalues.h"
#include "caml/domain_state.h"
#include "caml/roots.h"
#include <stdbool.h>

void caml_scan_shared_heap_from_stw(scanning_action f, void *data, const struct caml_heap_state* hs);

void caml_scan_minor_heap(scanning_action f, void *data, const caml_domain_state* domain);

typedef void (*memprof_scanning_action)(value block, value user_data,
                                        void *data);

void caml_iter_memprof_objects(memprof_scanning_action f, void *data, caml_domain_state *domain);

bool caml_is_bigarray(value v);

#ifndef Scannable_val
#define Scannable_tag(t) ((t) < No_scan_tag)
#define Scannable_hd(hd) Scannable_tag(Tag_hd(hd))
#define Scannable_val(val) Scannable_tag(Tag_val(val))
#endif

static inline void iter_object_fields(scanning_action f, void *data, value v) {
  header_t const hd = Hd_val(v);
  tag_t const tag = Tag_hd(hd);
  if (!Scannable_tag(tag))
    return;
  size_t i = 0;
  if (Closure_tag == tag) {
    i = Start_env_closinfo(Closinfo_val(v));
  }
  for (; i < Wosize_hd(hd); i++) {
    value const fv = Field(v, i);
    /* blocks, but skip atoms */
    if (Is_block(fv) && Wosize_val(fv))
      f(data, fv, NULL);
  }
}

