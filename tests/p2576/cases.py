"""Bytes of one Storage: what is accepted and runs, and the wrong program beside it.

`RIGHT` runs.  `WRONG` breaks one thing and names the check that must stop it.
A body stands where `raw` and `allocation` are the parts of one new backing of
`Counter`, which has four bytes; `k` is 2 and `c` is true.
"""

BOUNDS = "RAW-BOUNDS"
UNWRITTEN = "P4-UNSPECIFIED-READ"

CALL = "work(usize(2), true)"
END = "deallocate(allocation, raw);"


def program(body, end=END, before=""):
    return f"""struct Counter {{ amount: u32 }}
{before}fn work(k: usize, c: bool) -> unit {{
    match try_allocate_one<Counter>() {{
        None => {{ unit }},
        Some(grant) => {{
            let OneBacking {{ allocation, raw }} = grant;
            {body}
            {end}
            unit
        }},
    }}
}}
fn main() -> unit {{ {CALL} }}
"""


def lent(body):
    return f"loan_read(raw) {{ |s| {body} unit }};"


def two(body):
    """`s` and `d` are different backings; both have four bytes."""
    return ("match try_allocate_one<Counter>() { None => { unit }, Some(more) => { "
            "let OneBacking { allocation: allocation2, raw: raw2 } = more; "
            f"loan_read(raw) {{ |s| loan_read(raw2) {{ |d| {body} unit }} }}; "
            "deallocate(allocation2, raw2); unit }, };")


def put(at, value, name="s"):
    return f"storage_write_byte({name}, {at}, byte(u8({value})));"


def same(at, value, name="s", n=0):
    return (f"let v{n} = storage_read_byte({name}, {at}); let x{n} = u8(v{n}); "
            f"assert(x{n} == u8({value}));")


def copy(d, di, s, si, n):
    return f"copy_raw_bytes({d}, usize({di}), {s}, usize({si}), usize({n}));"


def each(values, name="s"):
    return " ".join(put(f"usize({i})", v, name) for i, v in enumerate(values))


def all_same(values, name="s"):
    return " ".join(same(f"usize({i})", v, name, i) for i, v in enumerate(values))


def loop(body, end="storage_len(s)"):
    return (f"let last = loop (i = usize(0)) {{ if (i < {end}) {{ {body} continue(i + usize(1)); }} "
            "else { break i; } };")


def choose(yes, no, test="c"):
    return f"if ({test}) {{ {yes} unit }} else {{ {no} unit }};"


ADD = ("let total = loop (i = usize(0), t = u32(0)) { if (i < storage_len(s)) { "
       "let v = storage_read_byte(s, i); let x = u8(v); let low = t % u32(1000); "
       "continue(i + usize(1), low + u32(x)); } else { break t; } }; ")

SOME = """fn some(c: bool) -> Option<u8> {
    if (c) { Option<u8>::Some(u8(3)) } else { Option<u8>::None }
}
"""

# In this call no path reaches the copy, and the first byte that `a` leaves to
# `b` there is past every range that fits.
NO_PATH = """struct Three { x: u8, y: u8, z: u8 }
fn work(a: usize, b: usize) -> u8 {
    match try_allocate_one<Three>() {
        None => { u8(0) },
        Some(grant) => {
            let OneBacking { allocation, raw } = grant;
            if (a < usize(3)) { unit } else { deallocate(allocation, raw); return u8(9); };
            loan_read(raw) { |s| if (a == b) { copy_raw_bytes(s, b, s, b, usize(1)); unit } else { unit } };
            deallocate(allocation, raw);
            u8(1)
        },
    }
}
fn main() -> unit { let got = work(usize(3), usize(0)); unit }
"""

TYPED = """let slot = into_slot<Counter>(raw);
            let life = lifetime_domain();
            let made = loan_read(life) { |alive| initialize(slot, Counter { amount: u32(9) }, alive) };
            let seen = loan_read(life) { |alive|
                let r = ref_from_ptr(read, made, alive);
                read(r@amount) };
            assert(seen == u32(9));
            let empty = loan_exclusive_read(life) { |ending| destroy(made, ending) };
            let bytes = erase_slot<Counter>(empty);
            finalize_domain(life);
            """
TYPED_END = "deallocate(allocation, bytes);"

RIGHT = {
    "length": program(lent("let n = storage_len(s); assert(n == usize(4));")),
    "write-read": program(lent(each([1, 2, 3, 255]) + all_same([1, 2, 3, 255]))),
    "last-write": program(lent(put("usize(1)", 4) + put("usize(1)", 5) + same("usize(1)", 5))),
    "guard": program(lent(choose(put("k", 7) + same("k", 7), "", "k < storage_len(s)"))),
    "assert": program(lent("assert(k < usize(4)); " + put("k", 7) + "let j = k; " + same("j", 7))),
    "named-ref": program(lent("let t = s; " + put("k % usize(4)", 1, "t") + put("usize(3)", 7, "t")
                              + same("usize(3)", 7))),
    "again": program(lent(put("usize(0)", 6)) + lent(same("usize(0)", 6))),
    "moved": program("let kept = raw; loan_read(kept) { |s| " + put("usize(0)", 6)
                     + same("usize(0)", 6) + "unit };", "deallocate(allocation, kept);"),
    "copy": program(two(each([1, 2, 3, 4]) + copy("d", 0, "s", 0, 4) + all_same([1, 2, 3, 4], "d"))),
    "copy-variable": program(two(each([1, 2, 3, 4]) + each([5, 6, 7, 8], "d")
                                 + "assert(k < usize(3)); copy_raw_bytes(d, k, s, usize(1), usize(2)); "
                                 + all_same([5, 6, 2, 3], "d"))),
    "copy-surely-reaches": program(two(each([1, 2, 3, 4]) + "assert(k < usize(3)); assert(k > usize(0)); "
                                       "copy_raw_bytes(d, k, s, usize(0), usize(2)); " + same("usize(2)", 1, "d"))),
    "forward": program(lent(each([1, 2, 3, 4]) + copy("s", 1, "s", 0, 3) + all_same([1, 1, 2, 3]))),
    "backward": program(lent(each([1, 2, 3, 4]) + copy("s", 0, "s", 1, 3) + all_same([2, 3, 4, 4]))),
    "in-place": program(lent(each([1, 2, 3, 4]) + copy("s", 0, "s", 0, 4) + all_same([1, 2, 3, 4]))),
    "copy-unwritten": program(two(put("usize(1)", 9) + copy("d", 0, "s", 0, 4) + same("usize(1)", 9, "d"))),
    "nothing-at-end": program(two(copy("d", 4, "s", 4, 0))),
    "nothing": program(lent(put("usize(0)", 1) + copy("s", 0, "s", 1, 0) + same("usize(0)", 1))),
    "both-arms": program(lent(choose(put("usize(1)", 7), put("usize(1)", 8)) + same("usize(1)", 7))),
    "both-arms-variable": program(lent("assert(k < usize(4)); " + choose(put("k", 7), put("k", 8))
                                       + same("k", 7))),
    "copy-in-arms": program(two(each([1, 2, 3, 4]) + choose(copy("d", 0, "s", 1, 2), copy("d", 0, "s", 0, 3))
                                + same("usize(1)", 3, "d"))),
    "match": program(lent("let o = some(c); match o { "
                          f"None => {{ {put('usize(2)', 5)} unit }}, "
                          "Some(got) => { storage_write_byte(s, usize(2), byte(got)); unit }, }; "
                          + same("usize(2)", 3)), before=SOME),
    # What one arm wrote is gone with the backing.
    "written-and-released-in-arms": program("assert(k < usize(4)); "
                                            + choose(lent(put("k", 7)) + END, END), ""),
    "written-released-and-returned": program("assert(k < usize(4)); if (c) { " + lent(put("k", 7)) + END
                                             + " return unit; } else { " + END + " return unit; };", ""),
    "copy-on-no-path": NO_PATH,
    "loop-read": program(lent(each([1, 2, 3, 4]) + ADD + "assert(total == u32(10));")),
    "loop-write": program(lent(loop(put("i", 3) + same("i", 3)))),
    "loop-overwrite": program(lent(each([1, 2, 3, 4]) + loop(put("i", 3)) + ADD + "assert(total == u32(12));")),
    "typed-after": program(lent(each([1, 2, 3, 4])) + TYPED + "loan_read(bytes) { |s| "
                           + put("usize(0)", 5) + same("usize(0)", 5) + "unit };", TYPED_END),
    "slot-never-filled": program(lent(each([1, 2, 3, 4])) + "let slot = into_slot<Counter>(raw); "
                                 "let bytes = erase_slot<Counter>(slot); loan_read(bytes) { |s| "
                                 + all_same([1, 2, 3, 4]) + "unit };", TYPED_END),
    "own-name": program("let n = storage_len(k); assert(n == usize(3));",
                        before="fn storage_len(x: usize) -> usize { assert(x < usize(9)); x + usize(1) }\n"),
}

WRONG = {
    # The range.
    "read-at-length": (program(lent(each([1, 2, 3, 4]) + same("usize(4)", 0))), BOUNDS),
    "write-at-length": (program(lent(put("storage_len(s)", 0))), BOUNDS),
    "write-unproved": (program(lent(put("k", 0))), BOUNDS),
    "read-unproved": (program(lent(each([1, 2, 3, 4]) + same("k", 0))), BOUNDS),
    "guard-too-wide": (program(lent(choose(put("k", 7), "", "k <= storage_len(s)"))), BOUNDS),
    "wrong-arm": (program(lent(choose("", put("k", 7), "k < storage_len(s)"))), BOUNDS),
    "copy-past-target": (program(two(each([1, 2, 3, 4]) + copy("d", 2, "s", 0, 3))), BOUNDS),
    "copy-past-source": (program(two(each([1, 2, 3, 4]) + copy("d", 0, "s", 2, 3))), BOUNDS),
    "copy-target-only": (program(two("assert(k < usize(3)); copy_raw_bytes(d, k, s, k + usize(1), usize(2));")),
                         BOUNDS),
    "copy-count": (program(two("copy_raw_bytes(d, usize(0), s, usize(0), k);")), BOUNDS),
    "copy-wraps": (program(two("copy_raw_bytes(d, usize(2), s, usize(0), usize(18446744073709551615));")),
                   BOUNDS),
    "nothing-past-target": (program(two(copy("d", 5, "s", 0, 0))), BOUNDS),
    "nothing-past-source": (program(two(copy("d", 0, "s", 5, 0))), BOUNDS),
    "loop-past": (program(lent(loop(put("i", 3), "usize(5)"))), BOUNDS),
    # The bytes that no path to the read left out.
    "unwritten": (program(lent(same("usize(0)", 0))), UNWRITTEN),
    "neighbour": (program(lent(put("usize(0)", 1) + same("usize(1)", 0))), UNWRITTEN),
    "other-offset": (program(lent("assert(k < usize(3)); " + put("k", 7) + same("k + usize(1)", 7))), UNWRITTEN),
    "one-arm": (program(lent(choose(put("usize(1)", 7), "") + same("usize(1)", 7))), UNWRITTEN),
    "one-arm-variable": (program(lent("assert(k < usize(4)); " + choose(put("k", 7), "") + same("k", 7))),
                         UNWRITTEN),
    "arms-differ": (program(lent(choose(put("usize(1)", 7), put("usize(2)", 7)) + same("usize(1)", 7))),
                    UNWRITTEN),
    "one-match-arm": (program(lent("let o = some(c); match o { None => { unit }, "
                                   "Some(got) => { storage_write_byte(s, usize(2), byte(got)); unit }, }; "
                                   + same("usize(2)", 3)), before=SOME), UNWRITTEN),
    "copied-unwritten": (program(two(put("usize(1)", 9) + copy("d", 0, "s", 0, 4) + same("usize(0)", 9, "d"))),
                         UNWRITTEN),
    "copy-ends-written": (program(two(put("usize(0)", 9, "d") + copy("d", 0, "s", 0, 1)
                                      + same("usize(0)", 9, "d"))), UNWRITTEN),
    "copy-may-end-written": (program(two(each([5, 6, 7, 8], "d") + "assert(k < usize(4)); "
                                         "copy_raw_bytes(d, k, s, usize(0), usize(1)); "
                                         + same("usize(3)", 8, "d"))), UNWRITTEN),
    "copy-may-not-reach": (program(two(each([1, 2, 3, 4]) + "assert(k < usize(2)); "
                                       "copy_raw_bytes(d, k, s, usize(0), usize(2)); "
                                       + same("usize(0)", 1, "d"))), UNWRITTEN),
    "copy-over-variable": (program(two("assert(k < usize(4)); " + put("k", 9, "d")
                                       + "copy_raw_bytes(d, k, s, usize(0), usize(1)); " + same("k", 9, "d"))),
                           UNWRITTEN),
    "copy-ends-variable": (program(two("assert(k < usize(4)); " + put("k", 9, "d") + copy("d", 0, "s", 0, 4)
                                       + same("k", 9, "d"))), UNWRITTEN),
    "copy-in-one-arm": (program(two(each([5, 6, 7, 8], "d") + choose(copy("d", 0, "s", 0, 1), "")
                                    + same("usize(0)", 5, "d"))), UNWRITTEN),
    "shifted-before-read": (program(lent(put("usize(0)", 1) + copy("s", 1, "s", 0, 3) + same("usize(2)", 1))),
                            UNWRITTEN),
    "loop-may-not-run": (program(lent(loop(put("usize(0)", 1), "k") + same("usize(0)", 1))), UNWRITTEN),
    "loop-ends-written": (program(two(put("usize(0)", 1, "d")
                                      + loop(same("usize(0)", 1, "d") + copy("d", 0, "s", 0, 1)))), UNWRITTEN),
    "loop-ends-later": (program(two(each([1, 2, 3, 4], "d") + loop(
        same("usize(3)", 4, "d") + copy("d", 1, "d", 0, 3) + copy("d", 0, "s", 0, 1)))), UNWRITTEN),
    "other-backing": (program(two(put("usize(0)", 1) + same("usize(0)", 1, "d"))), UNWRITTEN),
    # The bytes of an ended value are not the value, and the value is not its bytes.
    "typed-then-read": (program(lent(each([1, 2, 3, 4])) + TYPED + "loan_read(bytes) { |s| "
                                + same("usize(0)", 9) + "unit };", TYPED_END), UNWRITTEN),
    "typed-then-read-variable": (program("assert(k < usize(4)); " + lent(put("k", 1)) + TYPED
                                         + "loan_read(bytes) { |s| " + same("k", 1) + "unit };", TYPED_END),
                                 UNWRITTEN),
    # The claim.
    "release-inside": (program("loan_read(raw) { |s| deallocate(allocation, raw); unit };", ""), "P3-REF-CONFLICT"),
    "slot-inside": (program("loan_read(raw) { |s| let slot = into_slot<Counter>(raw); unit };"),
                    "P3-REF-CONFLICT"),
    "after-release": (program("deallocate(allocation, raw); " + lent(put("usize(0)", 1)), ""),
                      "P3-USE-AFTER-CONSUME"),
    "after-slot": (program("let slot = into_slot<Counter>(raw); " + lent(put("usize(0)", 1))
                           + "let bytes = erase_slot<Counter>(slot);", TYPED_END), "P3-USE-AFTER-CONSUME"),
}

# Refused with whatever check comes first; no program of this shape is chosen.
REFUSED = {
    "escape": program("let out = loan_read(raw) { |s| s };"),
    "write-loan": program("loan_write(raw) { |s| unit };"),
    "not-byte": program(lent("storage_write_byte(s, usize(0), u8(1));")),
    "narrow-offset": program(lent("storage_write_byte(s, u32(0), byte(u8(1)));")),
    "arity": program(lent("storage_write_byte(s, usize(0));")),
    "claim-itself": program("let n = storage_len(raw);"),
    "parameter": program(lent("fill(s);"),
                         before="fn fill(s: ref<read, Storage>) -> unit { " + put("usize(0)", 1) + " unit }\n"),
    "parameter-claim": program("", before="fn look(x: Storage) -> Storage { "
                               "loan_read(x) { |s| " + put("usize(0)", 1) + " unit }; x }\n"),
    "unchecked": program(lent("let v = unchecked storage_read_byte(s, usize(0));")),
    "never-initialized": program(lent(each([1, 0, 0, 0])) + """let slot = into_slot<Counter>(raw);
            let life = lifetime_domain();
            let seen = loan_read(life) { |alive| let r = ref_from_ptr(read, slot, alive); read(r@amount) };
            finalize_domain(life); let bytes = erase_slot<Counter>(slot);""", TYPED_END),
}
