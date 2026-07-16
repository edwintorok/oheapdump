let alloc_any (alloc : Gc.Memprof.allocation) =
  Some alloc.callstack

let tracker = Gc.Memprof.{
  alloc_minor = alloc_any;
  alloc_major = alloc_any;
  promote = Option.some;
  dealloc_minor = ignore;
  dealloc_major = ignore
}

external dump_heap : unit -> int = "stub_dump_heap_noalloc" [@@noalloc]

let (_ : Gc.Memprof.t) =
  Gc.Memprof.start ~sampling_rate:1e-3 ~callstack_size:1 tracker
