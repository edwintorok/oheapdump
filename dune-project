(lang dune 3.24)

(name oheapdump)

(generate_opam_files true)

(source
 (github edwintorok/oheapdump))

(authors "Edwin Török <edwin@tarides.com>")

(maintainers "Edwin Török <edwin@tarides.com>")

(license "LGPL-2.1-or-later WITH OCaml-LGPL-linking-exception + Apache-2.0")

;(documentation https://url/to/documentation)

(package
 (name oheapdump)
 (synopsis "Dump OCaml heap as value graph")
 (description "Creates a heap dump that can be loaded into Perfetto, compatible with ART Heap Graphs")
 (depends (ocaml (= 5.5)))
 (tags ("heapdump")))

; See the complete stanza docs at https://dune.readthedocs.io/en/stable/reference/dune-project/index.html
