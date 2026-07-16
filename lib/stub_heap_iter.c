/**************************************************************************/
/*                                                                        */
/*                                 OCaml                                  */
/*                                                                        */
/*      KC Sivaramakrishnan, Indian Institute of Technology, Madras       */
/*                 Stephen Dolan, University of Cambridge                 */
/*                                                                        */
/*   Copyright 2015 Indian Institute of Technology, Madras                */
/*   Copyright 2015 University of Cambridge                               */
/*                                                                        */
/*   All rights reserved.  This file is distributed under the terms of    */
/*   the GNU Lesser General Public License version 2.1, with the          */
/*   special exception on linking described in the file LICENSE.          */
/*                                                                        */
/**************************************************************************/

#define CAML_NAME_SPACE
#define CAML_INTERNALS
#include "stub_heap_iter.h"
#include "heap_internals.h"
#include <pthread.h>
/* based on runtime/shared_heap.c */

static inline void caml_iter_large(scanning_action const f, void *const data,
                                   const large_alloc *la) {
  for (; la; la = la->next) {
    value const v = Val_hp((value *)((char *)la + LARGE_ALLOC_HEADER_SZ));
    f(data, v, NULL);
  }
}

static inline void caml_iter_pool(scanning_action const f, void *const data,
                                  const pool *a) {
  for (; a; a = a->next) {
    sizeclass const sz = a->sz;
    const header_t *p = POOL_FIRST_BLOCK(a, sz);
    const header_t *const end = POOL_END(a);
    mlsize_t const wh = wsize_sizeclass[sz];
    while (p + wh <= end) {
      header_t const hd = Hd_hp(p);
      if (!POOL_BLOCK_FREE_HD(hd)) {
        f(data, Val_hp(p), NULL);
      } else {
        p += wh * Wosize_hd(hd); /* skip contiguous free blocks */
      }
      p += wh;
    }
  }
}

void caml_scan_shared_heap_from_stw(scanning_action f, void *data,
                                    const struct caml_heap_state *const hs) {
  caml_iter_large(f, data, hs->swept_large);
  caml_iter_large(f, data, hs->unswept_large);
  for (sizeclass i = 0; i < NUM_SIZECLASSES; i++) {
    caml_iter_pool(f, data, hs->avail_pools[i]);
    caml_iter_pool(f, data, hs->full_pools[i]);
    caml_iter_pool(f, data, hs->unswept_avail_pools[i]);
    caml_iter_pool(f, data, hs->unswept_full_pools[i]);
  }
}

void caml_scan_minor_heap(scanning_action f, void *data,
                          const caml_domain_state *domain) {
  const struct caml_minor_tables *const mt = domain->minor_tables;
  /* we don't dump all the garbage values from the minor heap, just the ones
   * referenced from a root or the major heap */
  {
    const struct caml_ref_table *const rt = &mt->major_ref;
    for (value *const *r = rt->base; r < rt->ptr; r++) {
      f(data, **r, NULL);
    }
  }
  {
    /* ephemerons also use additional memory,
     * note that they have an Abstract tag so won't add any strong references */
    const struct caml_ephe_ref_table *const ert = &mt->ephe_ref;
    for (const struct caml_ephe_ref_elt *er = ert->base; er < ert->ptr; er++) {
      f(data, er->ephe, NULL);
    }
  }
  {
    /* dump custom values, these use additional memory beyond the minor heap
     * size */
    const struct caml_custom_table *const ct = &mt->custom;
    for (const struct caml_custom_elt *c = ct->base; c < ct->ptr; c++) {
      f(data, c->block, NULL);
    }
  }
}

static inline void caml_iter_memprof_entries(memprof_scanning_action const f,
                                             void *const data,
                                             const entries_s *const entries) {
  for (size_t i = 0; i < entries->size; i++) {
    const struct entry_s *const e = &entries->t[i];
    if (!e->offset && (e->block != Val_unit))
      f(e->block, e->user_data, data);
  }
}

void caml_iter_memprof_objects(memprof_scanning_action const f,
                               void *const data,
                               caml_domain_state *const domain) {
  const memprof_domain_t md = domain->memprof;
  caml_iter_memprof_entries(f, data, &md->entries);
  for (const struct memprof_thread_s *mt = md->threads; mt; mt = mt->next) {
    caml_iter_memprof_entries(f, data, &mt->entries);
  }
}

bool caml_is_bigarray(value v) {
  return (Custom_tag == Tag_val(v)) && (&caml_ba_ops == Custom_ops_val(v));
}
