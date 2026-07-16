#ifndef STUB_HEAPDUMP_ENCODE_H
#define STUB_HEAPDUMP_ENCODE_H

#include "include/perfetto/public/protos/trace/profiling/heap_graph.pzc.h"
#include "include/perfetto/public/protos/trace/ps/process_tree.pzc.h"
#include "perfetto/public/pb_msg.h"
#include "perfetto/public/pb_packed.h"
#include "perfetto/public/protos/trace/profiling/profile_common.pzc.h"
#include "perfetto/public/protos/trace/trace.pzc.h"
#include "perfetto/public/protos/trace/trace_packet.pzc.h"

#include <stdint.h>

typedef uintptr_t Objectid;
typedef uintptr_t Typeid;

struct heapdump {
  struct perfetto_protos_Trace trace;
  struct perfetto_protos_TracePacket tp;
  struct perfetto_protos_HeapGraph hg;
  uint64_t timestamp_ns;
  unsigned index;
  int pid;
  Objectid last_id;
  Typeid last_type_id;
};

#define Objectid_invalid ~0ULL

static inline void heapdump_graph_begin(struct heapdump hd[const 1]) {
  hd->last_id = Objectid_invalid;
  hd->last_type_id = ~0ULL;
  perfetto_protos_Trace_begin_packet(&hd->trace, &hd->tp);
  perfetto_protos_TracePacket_set_timestamp(&hd->tp, hd->timestamp_ns);
  perfetto_protos_TracePacket_begin_heap_graph(&hd->tp, &hd->hg);
  perfetto_protos_HeapGraph_set_pid(&hd->hg, hd->pid);
}

static inline void heapdump_graph_end(struct heapdump hd[const 1],
                                      bool const continued) {
  perfetto_protos_HeapGraph_set_continued(&hd->hg, continued);
  perfetto_protos_HeapGraph_set_index(&hd->hg, hd->index++);
  perfetto_protos_TracePacket_end_heap_graph(&hd->tp, &hd->hg);
  perfetto_protos_Trace_end_packet(&hd->trace, &hd->tp);
}

static inline void heapdump_process(struct heapdump hd[const 1],
                                    const char cmdline[const static 1]) {
  struct perfetto_protos_TracePacket tp;
  perfetto_protos_Trace_begin_packet(&hd->trace, &tp);
  {
    struct perfetto_protos_ProcessTree pt;
    perfetto_protos_TracePacket_begin_process_tree(&tp, &pt);
    {
      struct perfetto_protos_ProcessTree_Process proc;
      perfetto_protos_ProcessTree_begin_processes(&pt, &proc);
      perfetto_protos_ProcessTree_Process_set_pid(&proc, hd->pid);
      perfetto_protos_ProcessTree_Process_set_cstr_cmdline(&proc, cmdline);
      perfetto_protos_ProcessTree_end_processes(&pt, &proc);
    }
    perfetto_protos_TracePacket_end_process_tree(&tp, &pt);
  }
  perfetto_protos_Trace_end_packet(&hd->trace, &tp);
}

#define Field_id_default 1
#define Location_id_self 1

static inline void
heapdump_fields_locations(struct heapdump hd[const 1],
                          const char location[const static 1]) {
  {
    struct perfetto_protos_InternedString str;
    perfetto_protos_HeapGraph_begin_field_names(&hd->hg, &str);
    perfetto_protos_InternedString_set_iid(&str, Field_id_default);
    perfetto_protos_InternedString_set_cstr_str(&str, "");
    perfetto_protos_HeapGraph_end_field_names(&hd->hg, &str);
  }
  {
    struct perfetto_protos_InternedString str;
    perfetto_protos_HeapGraph_begin_location_names(&hd->hg, &str);
    perfetto_protos_InternedString_set_iid(&str, Location_id_self);
    perfetto_protos_InternedString_set_cstr_str(&str, location);
    perfetto_protos_HeapGraph_end_location_names(&hd->hg, &str);
  }
}

static inline void heapdump_packet_split(struct heapdump hd[const 1]) {
#if 0
  heapdump_graph_end(hd, true);
  heapdump_graph_begin(hd);
  heapdump_fields_locations(hd, "");
#endif
}

static inline void heapdump_begin(struct heapdump hd[const 1],
                                  struct PerfettoPbMsgWriter writer[const 1],
                                  int const pid,
                                  const char cmdline[const static 1],
                                  uint64_t const timestamp_ns) {
  memset(hd, 0, sizeof(*hd));
  PerfettoPbMsgInit(&hd->trace.msg, writer);
  hd->pid = pid;
  hd->timestamp_ns = timestamp_ns;
  heapdump_process(hd, cmdline);
  heapdump_graph_begin(hd);
  heapdump_fields_locations(hd, cmdline);
}

static inline void heapdump_end(struct heapdump hd[const 1]) {
  heapdump_graph_end(hd, false);
  PerfettoPbMsgFinalize(&hd->trace.msg);
  PerfettoStreamWriterUpdateWritePtr(&hd->trace.msg.writer->writer);
}

struct object_refs {
  struct PerfettoPbPackedMsgUint64 reference_object_ids;
  Objectid last_id;
  size_t count;
};

struct roots {
  struct perfetto_protos_HeapGraphRoot root;
  struct object_refs refs;
};

static inline void heapdump_roots_begin(struct heapdump hd[const 1],
                                        struct roots roots[const 1],
                                        bool const is_global) {
  perfetto_protos_HeapGraph_begin_roots(&hd->hg, &roots->root);
  perfetto_protos_HeapGraphRoot_set_root_type(
      &roots->root, is_global ? perfetto_protos_HeapGraphRoot_ROOT_JNI_GLOBAL
                              : perfetto_protos_HeapGraphRoot_ROOT_JAVA_FRAME);
  perfetto_protos_HeapGraphRoot_begin_object_ids(
      &roots->root, &roots->refs.reference_object_ids);
  roots->refs.last_id = Objectid_invalid;
}

static inline void heapdump_object_reference(struct object_refs oref[const 1],
                                             Objectid const id) {
  /* in an array emit consecutive references only once.
   * we don't fully deduplicate the set of references, because that'd require
   * using either additional memory or time */
  if (oref->last_id != id)
    PerfettoPbPackedMsgUint64Append(&oref->reference_object_ids, id);
  oref->last_id = id;
}

static inline void
heapdump_roots_reference_object_id(struct roots roots[const 1],
                                   Objectid const id) {
  heapdump_object_reference(&roots->refs, id);
}

static inline void heapdump_roots_end(struct heapdump hd[const 1],
                                      struct roots roots[const 1]) {
  perfetto_protos_HeapGraphRoot_end_object_ids(
      &roots->root, &roots->refs.reference_object_ids);
  perfetto_protos_HeapGraph_end_roots(&hd->hg, &roots->root);
  heapdump_packet_split(hd);
}

struct object {
  struct perfetto_protos_HeapGraphObject obj;
};

static inline void heapdump_object_begin(struct heapdump hd[const 1],
                                         Objectid const id,
                                         Typeid const type_id,
                                         uint64_t const size,
                                         struct object object[const 1]) {
  struct perfetto_protos_HeapGraphObject *const obj = &object->obj;
  perfetto_protos_HeapGraph_begin_objects(&hd->hg, obj);
  /*  if (hd->last_id && id >= hd->last_id)
      perfetto_protos_HeapGraphObject_set_id_delta(obj, id - hd->last_id);
    else*/
  perfetto_protos_HeapGraphObject_set_id(obj, id);
  hd->last_id = id;
  /*  if (hd->last_type_id && type_id >= hd->last_type_id)
      perfetto_protos_HeapGraphObject_set_heap_type_delta(
          obj, type_id - hd->last_type_id);
    else*/
  perfetto_protos_HeapGraphObject_set_type_id(obj, type_id);
  hd->last_type_id = type_id;
  /* TODO: could have special type id for tuples of size 1 and 2, so we don't
   * need to emit the size here */
  perfetto_protos_HeapGraphObject_set_self_size(obj, size);
}

static inline void heapdump_object_end(struct heapdump hd[const 1],
                                       struct object object[const 1]) {
  perfetto_protos_HeapGraph_end_objects(&hd->hg, &object->obj);
  if (PerfettoStreamWriterAvailableBytes(&hd->hg.msg.writer->writer) < 4096)
    heapdump_packet_split(hd);
}

static inline void heapdump_object_fields(struct heapdump hd[const 1],
                                          struct object object[const 1],
                                          size_t fields) {
  /* Perfetto UI workaround: it needs field names for non-arrays */
  struct PerfettoPbPackedMsgUint64 field_ids;
  perfetto_protos_HeapGraphObject_begin_reference_field_id(&object->obj,
                                                           &field_ids);
  for (size_t i = 0; i < fields; i++)
    PerfettoPbPackedMsgUint64Append(&field_ids, Field_id_default);
  perfetto_protos_HeapGraphObject_end_reference_field_id(&object->obj,
                                                         &field_ids);
}

static inline void
heapdump_object_reference_id_begin(struct heapdump hd[const 1],
                                   struct object object[const 1],
                                   struct object_refs refs[const 1]) {
  perfetto_protos_HeapGraphObject_begin_reference_object_id(
      &object->obj, &refs->reference_object_ids);
  refs->last_id = Objectid_invalid;
  refs->count = 0;
}

/* TODO: emit only needed types, mark all <No_scan_tag as array so we don't have
 * to emit fake fields for those */

static inline void heapdump_object_id(struct heapdump hd[const 1],
                                      struct object object[const 1],
                                      struct object_refs refs[const 1],
                                      Objectid const id) {
  heapdump_object_reference(refs, id);
}

static inline void
heapdump_object_reference_id_end(struct heapdump hd[const 1],
                                 struct object object[const 1],
                                 struct object_refs refs[const 1]) {
  perfetto_protos_HeapGraphObject_end_reference_object_id(
      &object->obj, &refs->reference_object_ids);
}

enum heapdump_kind {
  HEAPDUMP_KIND_STRING = perfetto_protos_HeapGraphType_KIND_STRING,
  HEAPDUMP_KIND_ARRAY = perfetto_protos_HeapGraphType_KIND_ARRAY,
  HEAPDUMP_KIND_NOREF = perfetto_protos_HeapGraphType_KIND_NOREFERENCES
};

static inline void heapdump_type(struct heapdump hd[const 1],
                                 Typeid const type_id,
                                 const char class_name[const static 1],
                                 enum heapdump_kind const kind) {
  struct perfetto_protos_HeapGraphType hgt;
  perfetto_protos_HeapGraph_begin_types(&hd->hg, &hgt);
  perfetto_protos_HeapGraphType_set_id(&hgt, type_id);
  perfetto_protos_HeapGraphType_set_location_id(&hgt, Location_id_self);
  perfetto_protos_HeapGraphType_set_cstr_class_name(&hgt, class_name);
  perfetto_protos_HeapGraphType_set_kind(
      &hgt, (enum perfetto_protos_HeapGraphType_Kind)kind);
  perfetto_protos_HeapGraph_end_types(&hd->hg, &hgt);
}

#endif
