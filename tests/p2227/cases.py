"""Freeze the P6 Trial 18 witnesses and predictions on the released tree."""
from pathlib import Path
import hashlib
import json


def materialize(tests, cases):
    oracle = {}


    def freeze(name, row, text, *, changes=(), values=None, diagnostic=None, source=None):
        data = text.encode()
        (cases / f"{name}.nl").write_bytes(data)
        oracle[name] = {
            "row": row, "bytes": len(data), "sha256": hashlib.sha256(data).hexdigest(),
            "changes": changes, "values": values or {}, "diagnostic": diagnostic,
            "source": source,
        }


    def fixture(name, row, source, changes, values):
        text = (tests / source).read_text()
        freeze(name, row, text, changes=changes, values=values, source=source)
        return text


    def adapt(text, old, new):
        assert old in text, old
        return text.replace(old, new)


    def change(field, old, incoming, base="config"):
        return [base, field, old, incoming]


    red = fixture("a-direct-bound-0", "A", "p2208/replace-bound-control.nl",
                  [change(0, 39, 171)], {"main": {"old_copy": 39, "current": 171, "sibling": 226}})
    assert oracle["a-direct-bound-0"]["sha256"] == "eee40f880952cba27ab4380bab6475611142848c02dedbd91960cc4feb3e7a84"
    for field, old, incoming, peer in [(0, 39, 171, 226), (1, 53, 7, 199)]:
        values = {"main": {"old_copy": old, "current": incoming, "sibling": peer}}
        changes = [change(field, old, incoming)]
        if field:
            direct = adapt(red, "retries: u8(226), capacity: u8(39)", "capacity: u8(199), retries: u8(53)")
            direct = adapt(direct, "@capacity", "@dest").replace("@retries", "@capacity").replace("@dest", "@retries")
            direct = adapt(direct, "u8(171)", "u8(7)")
            freeze(f"a-direct-bound-{field}", "A", direct, changes=changes, values=values)
        else:
            direct = red
        freeze(f"a-direct-tail-{field}", "A",
               adapt(direct, "let prior = replace(lend, requested);\n        prior", "replace(lend, requested)"),
               changes=changes, values=values)
        for form in ("bound", "call-tail"):
            fixture(f"a-writer-{form}-{field}", "A", f"p2208/{form}-{field}.nl", changes, values)

    helper = (tests / "p2212/helper-argument-0.nl").read_text()
    for form in ("bound", "direct", "argument", "discard", "discard-copy"):
        for index in range(2):
            src = tests / f"p2212/helper-{form}-{index}.nl"
            if not src.exists():
                continue
            ch = change(0, 61, 143, "original") if not index else change(1, 83, 9, "original")
            text = src.read_text()
            if form == "discard":
                ch = change(0, 37, 149, "latch")
                v = {"revise_mode": {"displaced": 37, "latch.f0": 149, "latch.f1": 202}, "main": {"reported": 37}}
            else:
                old, current, nearby = (83, 9, 174) if index else (61, 143, 211)
                v = {"refresh_channel": {"prior": old, "current": current, "nearby": nearby}, "main": {"reported": old}}
            freeze(f"b-existing-{form}-{index}", "B", text, changes=[ch],
                   source=str(src.relative_to(tests)), values=v)
    independent = adapt(helper, "let result = prior;\n    result", "prior;\n    let separate = desired;\n    separate")
    freeze("b-independent", "B", independent, changes=[change(0, 61, 143, "original")],
           values={"refresh_channel": {"prior": 61, "current": 143, "nearby": 211}, "main": {"reported": 143}})
    equal = adapt(independent, "let separate = desired;", "let separate = u8(61);")
    freeze("b-equal-independent", "B", equal, changes=[change(0, 61, 143, "original")],
           values={"refresh_channel": {"prior": 61, "separate": 61, "current": 143, "nearby": 211},
                   "main": {"reported": 61}})
    discard = helper.split("fn refresh_channel")[0] + """fn refresh_channel(desired: u8, ignored: u8) -> unit {
    let original = ChannelCell{flags: u8(211), limit: u8(61)};
    loan_write(original@limit) { |permit| update_slot(permit, desired) };
    let current = original@limit;
    let sibling = original@flags;
    ignored;
    unit
}

fn main() -> unit {
    refresh_channel(u8(143), u8(17));
    refresh_channel(u8(19), u8(151));
    unit
}
"""
    freeze("b-unit-activations", "B", discard, changes=[change(0, 61, 143, "original"), change(0, 61, 19, "original")],
           values={"refresh_channel": [{"current": 143, "sibling": 211}, {"current": 19, "sibling": 211}]})
    copy_product = """struct ChannelCell { limit: u8, flags: u8 }

fn update_copy(first: ChannelCell, next: u8, second: ChannelCell) -> ChannelCell {
    let old = loan_write(first@limit) { |p| let prior = replace(p, next); prior };
    let current = first@limit;
    let intact = second@limit;
    let sibling = first@flags;
    ChannelCell{limit: current, flags: old}
}

fn main() -> unit {
    let original = ChannelCell{flags: u8(211), limit: u8(61)};
    let delivered = update_copy(original, u8(143), original);
    let old = delivered@flags;
    let current = delivered@limit;
    let intact = original@limit;
    let neighbor = original@flags;
    unit
}
"""
    freeze("b-product", "B", copy_product, changes=[change(0,61,143,"first")],
           values={"update_copy": {"old": 61, "current": 143, "intact": 61, "sibling": 211},
                   "main": {"old": 61, "current": 143, "intact": 61, "neighbor": 211}})
    for field, name in enumerate(("limit","flags")):
        second = """let another = loan_write(original@FIELD) { |second|
        let previous = WRITER(second, alternate);
        previous
    };""".replace("FIELD",name)
        for writer in ("replace","update_slot"):
            twowrites = adapt(helper, "refresh_channel(desired: u8)", "refresh_channel(desired: u8, alternate: u8)")
            twowrites = adapt(twowrites, "    let current", f"    {second.replace('WRITER', writer)}\n    let current")
            twowrites = adapt(twowrites, "    let result = prior;\n    result", "    return another;")
            twowrites = adapt(twowrites, "refresh_channel(incoming)", "refresh_channel(incoming, u8(19))")
            old = [143,211][field]
            current,sibling = [(19,211),(143,19)][field]
            freeze(f"c-{writer}-{field}", "C", twowrites,
                   changes=[change(0,61,143,"original"),change(field,old,19,"original")],
                   values={"refresh_channel":{"prior":61,"another":old,"current":current,"nearby":sibling},
                           "main":{"reported":old}})
    alias = """struct ChannelCell { limit: u8, flags: u8 }

fn update_twice(first: ref<write,u8>, next: u8, second: ref<write,u8>, later: u8) -> u8 {
    let one = replace(first, next);
    let two = replace(second, later);
    return two;
}

fn main() -> unit {
    let original = ChannelCell{flags: u8(211), limit: u8(61)};
    let old = loan_write(original@limit) { |same| update_twice(same, u8(143), same, u8(19)) };
    let current = original@limit;
    let sibling = original@flags;
    let received = old;
    unit
}
"""
    freeze("c-exact-aliased-formals", "C", alias,
           changes=[change(0,61,143,"original"),change(0,143,19,"original")],
           values={"update_twice":{"one":61,"two":143},"main":{"current":19,"sibling":211,"received":143}})

    def wide(w):
        return """struct Frame { length: WIDE, flags: u8 }

fn set_length(slot: ref<write,WIDE>, marker: u8, next: WIDE) -> WIDE {
    marker;
    let old = replace(slot, next);
    return old;
}

fn prepare(copy: Frame, marker: u8, count: WIDE, keep: Frame) -> Frame {
    let old = loan_write(copy@length) { |slot| set_length(slot, marker, count) };
    let next = copy@length;
    let other = keep@length;
    let flag = keep@flags;
    Frame{flags: flag, length: old}
}
fn main() -> unit {
    let original = Frame{flags: u8(211), length: WIDE(300)};
    let delivered = prepare(original, u8(27), WIDE(513), original);
    let old = delivered@length;
    let intact = original@length;
    let flag = delivered@flags;
    unit
}
""".replace("WIDE",w)
    for w in ("usize","u16"):
        freeze(f"d-{w}-writer", "D", wide(w), changes=[change(0,300,513,"copy")],
               values={"prepare":{"old":300,"next":513,"other":300,"flag":211},
                       "main":{"old":300,"intact":300,"flag":211}})

    block = adapt(helper, "let displaced = update_slot(permit, desired);\n        displaced",
                  "{ let displaced = update_slot(permit, desired); displaced }")
    block = adapt(block, "let prior = loan_write", "let prior = { loan_write")
    block = adapt(block, "\n    };\n    let current", "\n    } };\n    let current")
    block = adapt(block, "    result\n}", "    { let returned = result; returned }\n}")
    freeze("e-value-blocks", "E", block, changes=[change(0,61,143,"original")],
           values={"refresh_channel":{"prior":61,"current":143,"nearby":211,"result":61},"main":{"reported":61}})
    return_loan = helper[:helper.index("    let prior = loan_write")] + """    return loan_write(original@limit) { |permit|
        let prior = replace(permit, desired);
        prior
    };
}
""" + helper[helper.index("\nfn main()"):]
    freeze("e-return-operand", "E", return_loan, changes=[change(0,61,143,"original")],
           values={"main":{"reported":61}})

    terminal_template = helper.split("fn refresh_channel")[0] + """fn refresh_channel(short: bool, desired: u8) -> u8 {
    let original = ChannelCell{flags: u8(211), limit: u8(61)};
    let prior = if (short) {
        { return u8(229); }
    } else {
        { loan_write(original@limit) { |p| let old = update_slot(p, desired); old } }
    };
    let current = original@limit;
    let sibling = original@flags;
    let used = prior;
    used
}
fn main() -> unit {
    let short = PREDICATE;
    let delivered = refresh_channel(short, u8(143));
    let result = delivered;
    unit
}
"""
    for terminal in range(2):
        for taken in range(2):
            text = terminal_template.replace("PREDICATE", "usize(3) < usize(8)" if taken==0 else "usize(8) < usize(3)")
            if terminal:
                text = adapt(text, "{ return u8(229); }", "{ MIRROR }")
                text = adapt(text, "{ loan_write(original@limit) { |p| let old = update_slot(p, desired); old } }", "{ return u8(229); }")
                text = adapt(text, "MIRROR", "loan_write(original@limit) { |p| let old = update_slot(p, desired); old }")
            early = taken == terminal
            freeze(f"f-mixed-{terminal}-{taken}", "F", text,
                   changes=[] if early else [change(0,61,143,"original")],
                   values={"refresh_channel": {"@early": True, "original.f0":61,"original.f1":211} if early
                           else {"current":143,"sibling":211,"used":61},
                           "main":{"result":229 if early else 61}})
    for taken, length in enumerate((27,29)):
        fixture(f"f-adopted-{taken}", "F", f"p2099/then-unrendered-{length}.nl",
                [change(0,43,173,"cell")] if taken else [],
                {"main":{"previous":43,"current":173,"sibling":219} if taken else {"@early": True,"cell.f0":43,"cell.f1":219}})
    both = """fn pick(short: bool, one: u8, two: u8) -> u8 {
    if (short) { { return one; } } else { { return two; } }
}
fn main() -> unit {
    let first = usize(3) < usize(8);
    let second = usize(8) < usize(3);
    let one = pick(first, u8(229), u8(61));
    let two = pick(second, u8(229), u8(61));
    unit
}
"""
    freeze("f-both-terminal", "F", both, values={"main":{"one":229,"two":61}})
    for name, diagnostic in [("wrong-writer-actual","P3-TYPE-MISMATCH"),("escaping-loan-binding","P8-EXIT-DEPENDENCY")]:
        freeze(f"reject-{name}", "negative", (tests/f"p2208/{name}.nl").read_text(), diagnostic=diagnostic)
    freeze("reject-return-type", "negative", adapt(return_loan,"return loan_write(original@limit) { |permit|\n        let prior = replace(permit, desired);\n        prior\n    };", "return usize(513);"), diagnostic="P9-RETURN-TYPE")
    for label, value in [("unit","unit"),("copy","u8(17)")]:
        neg = adapt(return_loan, "|permit|\n        let prior = replace(permit, desired);\n        prior",
                    f"|permit|\n        {{ return {value}; }}")
        freeze(f"reject-loan-return-{label}", "negative", neg, diagnostic="P9-RETURN-CONTEXT")
    # Historical backend refusals now exercise their actual, distinct result
    # and effect obligations. The fixed A–F cases above retain their original
    # source bytes and predictions.
    bound = (tests / "p2208/bound-0.nl").read_text()
    for name, text in (
        ("equal-loan", adapt(bound, "\n        prior\n", "\n        let unrelated = u8(39);\n        unrelated\n")),
        ("equal-writer", adapt(bound, "    replace(target, next)\n",
                               "    let prior = replace(target, next);\n    u8(39)\n")),
    ):
        freeze("p2208-" + name, "regression", text, changes=[change(0,39,171)],
               values={"main":{"old_copy":39,"current":171,"sibling":226}})

    bound = (tests / "p2212/helper-bound-0.nl").read_text()
    for name, text in (
        ("equal-helper", adapt(bound, "let result = prior", "let result = u8(61)")),
        ("equal-loan", adapt(bound, "        displaced\n", "        u8(61)\n")),
    ):
        freeze("p2212-" + name, "regression", text, changes=[change(0,61,143,"original")],
               values={"refresh_channel":{"prior":61,"current":143,"nearby":211},
                       "main":{"reported":61}})

    bound = (tests / "p2212/helper-discard-0.nl").read_text()
    tail = "        change_mode(cell, u8(149))\n"
    direct = adapt(bound, "        let previous = change_mode(cell, u8(149));\n        previous\n", tail)
    alternate = "    let displaced = replace(cell, incoming);\n    u8(37)\n"
    other_helper = adapt(direct, "    displaced\n", "    let substitute = u8(37);\n    substitute\n")
    other_writer = adapt(direct, "    replace(cell, incoming)\n", alternate)
    for name, text in (
        ("discard-equal-other", adapt(bound, "    displaced\n", "    u8(37)\n")),
        ("direct-other-helper", other_helper),
        ("direct-other-writer", other_writer),
        ("bound-other-writer", adapt(bound, "    replace(cell, incoming)\n", alternate)),
        ("direct-extra-change", adapt(direct, tail, "        replace(cell, u8(37));\n" + tail)),
        ("legacy-other-helper", adapt(other_helper, "    latch@mode;\n    latch@mask;\n", "")),
        ("legacy-other-writer", adapt(other_writer, "    latch@mode;\n    latch@mask;\n", "")),
    ):
        effects = [change(0,37,149,"latch")]
        if name == "direct-extra-change":
            effects.insert(0, change(0,37,37,"latch"))
        freeze("p2212-" + name, "regression", text, changes=effects,
               values={"revise_mode":{"displaced":37,"latch.f0":149,"latch.f1":202},
                       "main":{"reported":37}})

    limit = adapt(wide("u16"), "u16(513)", "u16(65535)")
    freeze("u16-max", "regression", limit, changes=[change(0,300,65535,"copy")],
           values={"prepare":{"old":300,"next":65535,"other":300,"flag":211},
                   "main":{"old":300,"intact":300,"flag":211}})
    freeze("reject-u16-range", "regression", adapt(limit, "u16(65535)", "u16(65536)"),
           diagnostic="U16-LITERAL-RANGE")
    freeze("reject-u16-actual", "regression", adapt(limit, "u16(65535)", "usize(65535)"),
           diagnostic="P3-TYPE-MISMATCH")
    unit_value = adapt(discard, "loan_write(original@limit) { |permit| update_slot(permit, desired) };",
                      """loan_write(original@limit) { |permit|
        update_slot(permit, desired);
        let done = unit;
        done
    };""")
    unit_value = adapt(unit_value, "    ignored;\n    unit", "    ignored;\n    let done = unit;\n    done")
    freeze("unit-copy-result", "regression", unit_value,
           changes=[change(0,61,143,"original"),change(0,61,19,"original")],
           values={"refresh_channel":[{"current":143,"sibling":211},{"current":19,"sibling":211}]})

    direct = (tests / "p2227/direct-unit-actual.nl").read_text()
    effects = (tests / "p2227/effectful-unit-actual.nl").read_text()
    bound = adapt(direct, "        let incoming = consume(unit, u8(171));",
                  "        let token = unit;\n        let incoming = consume(token, u8(171));")
    for name, text, packages in (("rework-unit-direct", direct, 0),
                                 ("rework-unit-bound", bound, 1),
                                 ("rework-unit-effects", effects, 0)):
        observed = {"old_copy": 39, "current": 171, "sibling": 226}
        changes = [change(0, 39, 171, "dial")]
        if name == "rework-unit-effects":
            observed.update(old_copy=77, first=39)
            changes = [change(0, 39, 77, "dial"), change(0, 77, 171, "dial")]
        freeze(name, "regression", text, changes=changes, values={"main": observed})
        oracle[name]["unit_actuals"] = [["consume", 0, packages]]
    freeze("reject-rework-unit-actual", "regression",
           adapt(direct, "consume(unit, u8(171))", "consume(u8(1), u8(171))"),
           diagnostic="P3-TYPE-MISMATCH")
    collision = (tests / "p2227/unused-u16-collision.nl").read_text()
    freeze("reject-u16-unused-collision", "regression", collision,
           diagnostic="AVS-DECL-REGISTRATION")
    freeze("reject-u16-used-collision", "regression",
           collision + "fn use_width(arg: u16) -> u16 { arg }\n",
           diagnostic="AVS-DECL-REGISTRATION")

    composition = (tests / "p2227/scalar-and-field-loans.nl").read_text()
    opening, operations = composition.split("    let scalar = ", 1)
    scalar, field = ("    let scalar = " + operations).split("    let dial = ", 1)
    field, tail = ("    let dial = " + field).rsplit("    unit", 1)
    ending = "    unit" + tail
    effects = [change("root", 17, 73, "scalar"), change(0, 39, 171, "dial")]
    readings = {"scalar_old": 17, "scalar_current": 73, "old_copy": 39,
                "current": 171, "sibling": 226}
    freeze("compat-scalar-field", "regression", composition,
           changes=effects, values={"main": readings})
    freeze("compat-field-scalar", "regression", opening + field + scalar + ending,
           changes=effects[::-1], values={"main": readings})
    freeze("compat-scalar-before-after", "regression",
           adapt(composition, "    let scalar_old =", "    let before = scalar;\n    let scalar_old ="),
           changes=effects, values={"main": dict(readings, before=17)})
    return oracle
