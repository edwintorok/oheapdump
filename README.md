# TODO

This is an experiment to visualize the OCaml heap value reference graph by dumping it in an ART heap graph compatible format.
It only dumps the custom types, value pointers and reference graph, not the value contents, so even for a large
heap the heap dump can be reasonably small.

It uses a memprof profiler to assign names to some of the values in the heapgraph based on the allocation callsites.
TODO: extend this to also assign names to all parents of sampled blocks by patching `caml_modify/caml_initialize` in a new compiler configuration that is disabled by default.

Usage:
```
dune exec bin/main.exe
```
Then open `/tmp/heapdump.pb` in [Perftto](https://ui.perfetto.dev).

Dumping the heap uses a minimal amount of memory (it tries to avoid allocating C memory, other than the stack),
so might be usable for handling `Out_of_memory` or `caml_fatal_error`.

It currently requires `mmap`, so is not yet suitable for a unikernel, except in `Unix` mode.
Although this requirement can be removed to require just a file and seek operations on it,
 which might make it suitable for a Unikraft unikernel. TBD how this could be used from Solo5.

Curently it is very closely tied to compiler internals, so only works on OCaml 5.5

## Sample output

<img width="100%" alt="Screenshot of Perfetto showing main.ml reference" src="https://github.com/user-attachments/assets/8a45c650-80d1-4928-b1a5-9048923dfbff" />
<img width="100%" alt="Screenshot of Perfetto showing memory usage flamegraph" src="https://github.com/user-attachments/assets/91e06bcf-c790-46f7-9877-2ef7dac2055f" />


## Regenerating heap_graph.pzc.h

The generated headers are included in this repository, and they don't have any external dependencies.

Regenerating is only be necessary if new fields from an updated `.proto` definition is needed.

```
$ git clone https://github.com/google/perfetto.git 
$ tools/install-build-deps && ln -sf ../third_party protos/perfetto/ && tools/gn gen out/default && tools/gen_c_protos --proto protos/perfetto/trace/profiling/profile_common.proto --proto protos/perfetto/trace/profiling/deobfuscation.proto --proto protos/perfetto/trace/profiling/heap_graph.proto --proto protos/perfetto/trace/ps/process_tree.proto out/default
```

Or depending on the version:
```
$ tools/install-build-deps && ln -sf ../third_party protos/perfetto/ && tools/gn gen out/default && tools/gen_c_protos --proto protos/perfetto/trace/profiling/profile_common.proto --proto protos/perfetto/trace/profiling/deobfuscation.proto --proto protos/perfetto/third_party/android/art/heap_graph.proto --proto protos/perfetto/trace/ps/process_tree.proto out/default
```

