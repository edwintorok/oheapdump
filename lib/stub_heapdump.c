#define CAML_NAME_SPACE
#define CAML_INTERNALS
#include "caml/backtrace_prim.h"
#include "caml/bigarray.h"
#include "caml/custom.h"
#include "caml/globroots.h"
#include "caml/memprof.h"
#include "caml/mlvalues.h"
#include "caml/platform.h"
#include "caml/weak.h"
#include "perfetto_file_writer.h"
#include "stub_heap_iter.h"
#include "stub_heapdump_encode.h"
#include <fcntl.h>
#include <unistd.h>

#define Objectid_val(v) ((uintptr_t)v)

static inline void count_object_field(void *const data, value const field,
                                      volatile value *const ignored) {
  struct object_refs *oref = data;
  Objectid id = Objectid_val(field);
  if (oref->last_id != id)
    oref->count++;
  oref->last_id = id;
}

static inline void scan_object_field(void *const data, value const field,
                                     volatile value *const ignored) {
  struct object_refs *oref = data;
  heapdump_object_reference(oref, Objectid_val(field));
}

static const struct custom_operations *known_custom_operations[128];
static bool known_tags[Num_tags];

#define Typeid_custom_ops(ops) ((uintptr_t)ops)

static inline uint64_t Typeid_val(value v) {
  tag_t const tag = Tag_val(v);
  if (tag >= Num_tags)
    return No_scan_tag;
  if (Custom_tag == tag) {
    const struct custom_operations *ops = Custom_ops_val(v);
    /* Custom_tag */
    unsigned i = 0;
    for (;
         i < sizeof(known_custom_operations) / sizeof(*known_custom_operations);
         i++) {
      if (!known_custom_operations[i]) {
        known_custom_operations[i] = ops;
      }
      if (known_custom_operations[i] == ops)
        return Typeid_custom_ops(ops);
    }
    /* fall back to Custom_tag if there isn't more room */
  }

  known_tags[tag] = true;
  return tag;
}

#define Typeid_malloc ((uintptr_t)malloc)

/* TODO: change caml_ba proxy add new field to always store size,
 * so we don't need to use malloc_usable_size */
#include <malloc.h>

void scan_object(void *const data, value const v,
                 volatile value *const ignored) {
  if (!Is_block(v))
    return;
  struct heapdump *hd = data;
  uint64_t bigarray_ref_id = 0;
  size_t bigarray_size = 0;
  {
    struct object obj;
    heapdump_object_begin(hd, Objectid_val(v), Typeid_val(v), Bosize_val(v),
                          &obj);
    if (caml_is_bigarray(v)) {
      struct caml_ba_array *const ba = Caml_ba_array_val(v);
      const struct caml_ba_proxy *const proxy = ba->proxy;
      bigarray_size =
          proxy ? malloc_usable_size(proxy->data) : caml_ba_byte_size(ba);
      if (bigarray_size > 0) {
        const void *const data = proxy ? proxy->data : ba->data;
        bigarray_ref_id = Objectid_val(data);
        heapdump_object_fields(hd, &obj, 1);
        {
          struct object_refs refs;
          heapdump_object_reference_id_begin(hd, &obj, &refs);
          heapdump_object_id(hd, &obj, &refs, bigarray_ref_id);
          heapdump_object_reference_id_end(hd, &obj, &refs);
        }
      }
    } else if (Wosize_val(v) > 0) {
      {
        struct object_refs refs;
        refs.last_id = Objectid_invalid;
        refs.count = 0;
        /* perfetto UI workaround: field name count must match object count,
         * otherwise there is a SQL error about 'fname' */
        iter_object_fields(count_object_field, &refs, v);
        heapdump_object_fields(hd, &obj, refs.count);
      }
      {
        struct object_refs refs;
        heapdump_object_reference_id_begin(hd, &obj, &refs);
        iter_object_fields(scan_object_field, &refs, v);
        heapdump_object_reference_id_end(hd, &obj, &refs);
      }
    }
    heapdump_object_end(hd, &obj);
  }

  if (bigarray_ref_id > 0) {
    struct object obj;
    heapdump_object_begin(hd, bigarray_ref_id, Typeid_malloc, bigarray_size,
                          &obj);
    heapdump_object_end(hd, &obj);
  }
}

static const char *block_names[No_scan_tag] = {
    "block(0)",   "block(1)",   "block(2)",   "block(3)",   "block(4)",
    "block(5)",   "block(6)",   "block(7)",   "block(8)",   "block(9)",
    "block(10)",  "block(11)",  "block(12)",  "block(13)",  "block(14)",
    "block(15)",  "block(16)",  "block(17)",  "block(18)",  "block(19)",
    "block(20)",  "block(21)",  "block(22)",  "block(23)",  "block(24)",
    "block(25)",  "block(26)",  "block(27)",  "block(28)",  "block(29)",
    "block(30)",  "block(31)",  "block(32)",  "block(33)",  "block(34)",
    "block(35)",  "block(36)",  "block(37)",  "block(38)",  "block(39)",
    "block(40)",  "block(41)",  "block(42)",  "block(43)",  "block(44)",
    "block(45)",  "block(46)",  "block(47)",  "block(48)",  "block(49)",
    "block(50)",  "block(51)",  "block(52)",  "block(53)",  "block(54)",
    "block(55)",  "block(56)",  "block(57)",  "block(58)",  "block(59)",
    "block(60)",  "block(61)",  "block(62)",  "block(63)",  "block(64)",
    "block(65)",  "block(66)",  "block(67)",  "block(68)",  "block(69)",
    "block(70)",  "block(71)",  "block(72)",  "block(73)",  "block(74)",
    "block(75)",  "block(76)",  "block(77)",  "block(78)",  "block(79)",
    "block(80)",  "block(81)",  "block(82)",  "block(83)",  "block(84)",
    "block(85)",  "block(86)",  "block(87)",  "block(88)",  "block(89)",
    "block(90)",  "block(91)",  "block(92)",  "block(93)",  "block(94)",
    "block(95)",  "block(96)",  "block(97)",  "block(98)",  "block(99)",
    "block(100)", "block(101)", "block(102)", "block(103)", "block(104)",
    "block(105)", "block(106)", "block(107)", "block(108)", "block(109)",
    "block(110)", "block(111)", "block(112)", "block(113)", "block(114)",
    "block(115)", "block(116)", "block(117)", "block(118)", "block(119)",
    "block(120)", "block(121)", "block(122)", "block(123)", "block(124)",
    "block(125)", "block(126)", "block(127)", "block(128)", "block(129)",
    "block(130)", "block(131)", "block(132)", "block(133)", "block(134)",
    "block(135)", "block(136)", "block(137)", "block(138)", "block(139)",
    "block(140)", "block(141)", "block(142)", "block(143)", "block(144)",
    "block(145)", "block(146)", "block(147)", "block(148)", "block(149)",
    "block(150)", "block(151)", "block(152)", "block(153)", "block(154)",
    "block(155)", "block(156)", "block(157)", "block(158)", "block(159)",
    "block(160)", "block(161)", "block(162)", "block(163)", "block(164)",
    "block(165)", "block(166)", "block(167)", "block(168)", "block(169)",
    "block(170)", "block(171)", "block(172)", "block(173)", "block(174)",
    "block(175)", "block(176)", "block(177)", "block(178)", "block(179)",
    "block(180)", "block(181)", "block(182)", "block(183)", "block(184)",
    "block(185)", "block(186)", "block(187)", "block(188)", "block(189)",
    "block(190)", "block(191)", "block(192)", "block(193)", "block(194)",
    "block(195)", "block(196)", "block(197)", "block(198)", "block(199)",
    "block(200)", "block(201)", "block(202)", "block(203)", "block(204)",
    "block(205)", "block(206)", "block(207)", "block(208)", "block(209)",
    "block(210)", "block(211)", "block(212)", "block(213)", "block(214)",
    "block(215)", "block(216)", "block(217)", "block(218)", "block(219)",
    "block(220)", "block(221)", "block(222)", "block(223)", "block(224)",
    "block(225)", "block(226)", "block(227)", "block(228)", "block(229)",
    "block(230)", "block(231)", "block(232)", "block(233)", "block(234)",
    "block(235)", "block(236)", "block(237)", "block(238)", "block(239)",
    "block(240)", "block(241)", "block(242)", "block(243)", "block(244)",
    "block(245)", "block(246)", "block(247)", "block(248)", "block(249)",
    "block(250)",
};

static inline const char *Classname_tag(tag_t const tag) {
  /* don't add [] at the end of a type name,
   * unless we also have field names */
  switch (tag) {
  case 0:
    return "tuple/record/array";
  case Lazy_tag:
    return "Lazy";
  case Cont_tag:
    return "cont";
  case Forcing_tag:
    return "forcing";
  case Closure_tag:
    return "closure";
  case Object_tag:
    return "object";
  case Infix_tag:
    return "infix";
  case Forward_tag:
    return "forward";
  case String_tag:
    return "string";
  case Double_tag:
    return "double";
  case Double_array_tag:
    return "double";
  case Abstract_tag: /* also No_scan_tag */
    return "abstract";
  case Custom_tag:
    return "custom";
  default:
    return tag > No_scan_tag ? "No_scan_tag" : block_names[tag];
  }
}

static inline enum heapdump_kind Kind_tag(tag_t const tag) {
  /* only return types that do not expect field names.
   * For scannable tags that means arrays
   * */
  if (Scannable_tag(tag))
    /* don't expect field names */
    return HEAPDUMP_KIND_ARRAY;
  if (String_tag == tag)
    /* not expected to reference other objects, so no fields */
    return HEAPDUMP_KIND_STRING;
  /* not expected to reference other objects, so no fields */
  return HEAPDUMP_KIND_NOREF;
}

void emit_types(struct heapdump hd[const 1]) {
  heapdump_packet_split(hd);
  for (unsigned tag = 0; tag < sizeof(known_tags) / sizeof(known_tags[0]);
       tag++) {
    if (known_tags[tag])
      heapdump_type(hd, tag, Classname_tag(tag), Kind_tag(tag));
  }
  for (unsigned i = 0;
       i < sizeof(known_custom_operations) / sizeof(known_custom_operations[0]);
       i++) {
    const struct custom_operations *const ops = known_custom_operations[i];
    if (!ops)
      break;
    heapdump_type(hd, Typeid_custom_ops(ops), ops->identifier,
                  HEAPDUMP_KIND_NOREF);
  }
  heapdump_type(hd, Typeid_malloc, "malloc", HEAPDUMP_KIND_NOREF);
}

static void scan_root(void *const data, value const v,
                      volatile value *const ignored) {
  struct roots *roots = data;
  heapdump_roots_reference_object_id(roots, Objectid_val(v));
}

static void
heapdump_globroots_from_stw_single(struct heapdump hd[const 1],
                                   const caml_domain_state *const domain) {
  struct roots roots;
  heapdump_roots_begin(hd, &roots, true);
  caml_scan_global_roots(scan_root, &roots);
  heapdump_roots_end(hd, &roots);
}

static void scan_memprof_entry_root(value const block, value const user_data,
                                    void *const data) {
  struct roots *roots = data;
  if (!Is_block(user_data) || Tag_val(user_data) || !Wosize_val(user_data))
    return;

  value const caller = Field(user_data, 0);

  heapdump_roots_reference_object_id(roots, Objectid_val(caller));
}

static void
heapdump_domain_roots_from_stw_single(struct heapdump hd[const 1],
                                      caml_domain_state *const domain) {
  struct roots roots;
  heapdump_roots_begin(hd, &roots, false);
  caml_do_roots(scan_root, 0, &roots, domain, 1);
  caml_memprof_scan_roots(scan_root, 0, &roots, domain, 0);
  caml_iter_memprof_objects(scan_memprof_entry_root, &roots, domain);
  heapdump_roots_end(hd, &roots);
}

static void scan_memprof_entry_type(value const block, value const user_data,
                                    void *const data) {
  struct heapdump *hd = data;
  if (!caml_debug_info_available())
    return;
  if (!Is_block(user_data) || Tag_val(user_data) || !Wosize_val(user_data))
    return;

  char classname[64];
  value const caller = Field(user_data, 0);
  debuginfo dbg = caml_debuginfo_extract(Backtrace_slot_val(caller));
  struct caml_loc_info li;
  caml_debuginfo_location(dbg, &li);
  if (li.loc_valid) {
    /* TODO: this might allocate? */
    snprintf(classname, sizeof(classname), "%s %s:%d:%d", li.loc_defname,
             li.loc_filename, li.loc_start_lnum, li.loc_start_chr);
    heapdump_type(hd, (uintptr_t)caller, classname, HEAPDUMP_KIND_ARRAY);
  }
}

static void scan_memprof_entry(value const block, value const user_data,
                               void *const data) {
  struct heapdump *hd = data;
  if (!Is_block(user_data) || Tag_val(user_data) || !Wosize_val(user_data))
    return;
  /* raw_backtrace_entry array */
  value const caller = Field(user_data, 0);
  {
    struct object obj;
    heapdump_object_begin(hd, Objectid_val(caller), (uintptr_t)caller,
                          0 /* TODO */, &obj);
    heapdump_object_fields(hd, &obj, 1);
    /* Create a reference from the memprof object to the sampled block,
     * with a new type that has the callsite as its name.
     * This might help identify some of values in memory.
     * */
    {
      struct object_refs refs;
      heapdump_object_reference_id_begin(hd, &obj, &refs);
      heapdump_object_reference(&refs, Objectid_val(block));
      heapdump_object_reference_id_end(hd, &obj, &refs);
    }
    heapdump_object_end(hd, &obj);
  }
}

static void
heapdump_domain_objects_from_stw_single(struct heapdump hd[const 1],
                                        caml_domain_state *const domain) {
  caml_do_roots(scan_object, 0, hd, domain, 1);
  caml_memprof_scan_roots(scan_object, 0, hd, domain, 0);
  caml_scan_minor_heap(scan_object, hd, domain);

  const struct caml_ephe_info *const ei = domain->ephe_info;
  for (value v = ei->live; v; v = Ephe_link(v)) {
    scan_object(hd, v, NULL);
  }
  for (value v = ei->todo; v; v = Ephe_link(v)) {
    scan_object(hd, v, NULL);
  }

  caml_iter_memprof_objects(scan_memprof_entry, hd, domain);
  caml_iter_memprof_objects(scan_memprof_entry_type, hd, domain);
}

static void
heapdump_globobjs_from_stw_single(struct heapdump hd[const 1],
                                  struct caml_heap_state *const hs) {
  caml_scan_global_roots(scan_object, hd);
  caml_scan_shared_heap_from_stw(scan_object, hd, hs);
  emit_types(hd);
}

static void stw_heapdump_handler(caml_domain_state *const domain,
                                 void *const data, int const num_participating,
                                 caml_domain_state **const participating) {
  struct heapdump *hd = data;
  /* we are now not running any OCaml code, so the heap won't change,
   * but this handler might run in parallel with other handlers */

  /* dump the global roots from just 1 domain */
  Caml_global_barrier_if_final(num_participating) {
    heapdump_globroots_from_stw_single(hd, domain);
  }
  static caml_plat_mutex mutex = CAML_PLAT_MUTEX_INITIALIZER;

  /* dump all the other per-domain roots */
  caml_plat_lock_blocking(&mutex);
  heapdump_domain_roots_from_stw_single(hd, domain);
  caml_plat_unlock(&mutex);

  /* wait until all roots are dumped */
  Caml_global_barrier_if_final(num_participating) {}

  /* dump all the other per-domain objects */
  caml_plat_lock_blocking(&mutex);
  heapdump_domain_objects_from_stw_single(hd, domain);
  caml_plat_unlock(&mutex);

  /* ensure we are finished dumping the heap, before we let any domain resume
   */
  Caml_global_barrier_if_final(num_participating) {
    heapdump_globobjs_from_stw_single(hd, domain->shared_heap);
  }
}

static void heapdump_all_domains(struct heapdump hd[1]) {
  /* we want a consistent snapshot of the heap,
   * so do not use the [leader_setup] which would run outside of a barrier */
  if (!caml_try_run_on_all_domains(stw_heapdump_handler, hd, NULL)) {
    /* we might already be inside an STW section,
     * e.g. if called from caml_fatal_error?
     * try to dump just the current domain and globals
     */
    static caml_plat_mutex mutex = CAML_PLAT_MUTEX_INITIALIZER;
    /* avoid nested calls */
    if (!caml_plat_try_lock(&mutex))
      return;

    caml_domain_state *domain = Caml_state;
    stw_heapdump_handler(domain, hd, 1, &domain);
    caml_plat_unlock(&mutex);
  }
}

static int heapdump(int const fd, int const pid,
                    const char cmdline[const static 1]) {
  struct heapdump hd;
  struct PerfettoStreamWriterImpl impl;
  struct PerfettoPbMsgWriter writer;
  /* TODO: without mmap, implement offset patching */
  PerfettoStreamWriterInit(&writer.writer, &impl, fd);
  if (impl.err)
    return impl.err;

  heapdump_begin(&hd, &writer, pid, cmdline, caml_time_counter());
  heapdump_all_domains(&hd);
  heapdump_end(&hd);

  munmap(impl.mapping, impl.len);
  ftruncate(fd, writer.writer.write_ptr - writer.writer.begin);
  return impl.err;
}

static int heapdump_hook(void) {
  pid_t pid = getpid();
  int fd = open("/tmp/heapdump.pb", O_CREAT | O_TRUNC | O_RDWR, 0o600);
  if (fd < 0)
    return errno;
  int err = heapdump(fd, pid, caml_executable_name());
  if (close(fd) < 0 && !err)
    err = errno;
  return err;
}

CAMLprim value stub_dump_heap_noalloc(value u) {
  return Val_int(heapdump_hook());
}
