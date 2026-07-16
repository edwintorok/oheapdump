
type ('a,'b,'c) t = {
  holder: ('a, 'b, 'c) Bigarray.Array1.t array
}

let[@inline never]set_a a =
  a.(0) <- String.make 20480 'y'

let () =
  let a = Array.make 3 "" in
  let s = String.make 1000 'x' in
  let t = Array.make 2000 { holder = Array.make 100 (Bigarray.(Array1.create char c_layout 40000))} in
  set_a a;
  Gc.full_major ();
  let err = Oheapdump.dump_heap () in
  Printf.eprintf "errno: %d\n%!" err;
  let _alive = Sys.opaque_identity s in
  let _alive2 = Sys.opaque_identity a in
  let _alive2 = Sys.opaque_identity t in
  ()
