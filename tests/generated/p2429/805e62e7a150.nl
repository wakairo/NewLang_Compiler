struct Node { p: u8, node: bool, payload: Option<ptr<Node>>, child: Option<ptr<Node>> }
fn put0(n: ref<write, Node>, v: u8) -> unit { store(n@p, v); unit }
fn get0(n: ref<read, Node>) -> u8 { read(n@p) }
fn put1(n: ref<write, Node>, v: bool) -> unit { store(n@node, v); unit }
fn get1(n: ref<read, Node>) -> bool { read(n@node) }
fn put2(n: ref<write, Node>, v: Option<ptr<Node>>) -> unit { store(n@payload, v); unit }
fn put3(n: ref<write, Node>, v: Option<ptr<Node>>) -> unit { store(n@child, v); unit }
fn f(x: u8) -> unit {
match try_allocate_one<Node>() { None => { unit }, Some(g0) => {
let OneBacking { allocation, raw } = g0; let a0 = allocation; let s0 = into_slot<Node>(raw); let d0 = lifetime_domain(); let p0 = loan_read(d0) { |s| initialize(s0, Node { child: Option<ptr<Node>>::None, node: true, payload: Option<ptr<Node>>::None, p: u8(26) }, s) };
loan_read(d0) { |s| let t0 = ref_from_ptr(write, p0, s); store(t0@node, true); unit };
loan_read(d0) { |s| let t1 = ref_from_ptr(read, p0, s); let t2 = read(t1@p); unit; unit };
loan_read(d0) { |s| let t3 = ref_from_ptr(read, p0, s); let t4 = get0(t3); unit; unit };
match try_allocate_one<Node>() { None => { let t5 = loan_exclusive_read(d0) { |z| destroy(p0, z) }; let t6 = erase_slot<Node>(t5); deallocate(a0, t6);
finalize_domain(d0);
unit }, Some(g1) => {
let OneBacking { allocation, raw } = g1; let a1 = allocation; let s1 = into_slot<Node>(raw); let d1 = lifetime_domain(); let p1 = loan_read(d1) { |s| initialize(s1, Node { node: true, child: Option<ptr<Node>>::None, payload: Option<ptr<Node>>::None, p: u8(79) }, s) };
loan_read(d0) { |s| let t7 = ref_from_ptr(write, p0, s); store(t7@node, false); unit };
loan_read(d1) { |s| let t8 = ref_from_ptr(write, p1, s); store(t8@child, Option<ptr<Node>>::Some(p1)); unit };
let t9 = loan_read(d1) { |s| let t10 = ref_from_ptr(read, p1, s); read(t10@payload) }; let t11 = loan_read(d1) { |s| let t12 = ref_from_ptr(read, p1, s); read(t12@child) }; match t11 { None => { assert(false); unit }, Some(t13) => { loan_read(d1) { |s| let t14 = ref_from_ptr(write, t13, s); store(t14@payload, t9); unit }; unit }, };
let t15 = loan_read(d1) { |s| let t16 = ref_from_ptr(read, p1, s); read(t16@child) }; match t15 { None => { assert(false); unit }, Some(t17) => { loan_read(d0) { |s| let t18 = ref_from_ptr(write, t17, s); replace(t18@child, Option<ptr<Node>>::None); unit }; unit }, };
loan_read(d1) { |s| let t19 = ref_from_ptr(read, p1, s); match read(t19@child) { None => { assert(false); unit }, Some(t20) => { let t21 = ref_from_ptr(read, t20, s); match read(t21@child) { None => { assert(false); unit }, Some(t22) => { let t23 = ref_from_ptr(read, t22, s); match read(t23@child) { None => { assert(false); unit }, Some(t24) => { let t25 = ref_from_ptr(write, t24, s); replace(t25@child, Option<ptr<Node>>::Some(p1)); unit }, } }, } }, } };
let t26 = loan_exclusive_read(d1) { |z| destroy(p1, z) }; let t27 = erase_slot<Node>(t26); deallocate(a1, t27);
finalize_domain(d1);
let t28 = loan_exclusive_read(d0) { |z| destroy(p0, z) }; let t29 = erase_slot<Node>(t28); deallocate(a0, t29);
finalize_domain(d0);
unit }, };
unit }, };
unit }
fn main() -> unit { f(u8(0)); f(u8(1)); unit }
