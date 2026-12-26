"""Spell the four contracts of a function that can fail (section 26.26a).

A cell names the contract, what is owned, the sum that answers, whether a
function stands between, how the function leaves, and where the caller takes
the answer apart. TRACES is written by hand for each contract. It holds for
every spelling, because no spelling may change who releases what.
"""

from itertools import product

HEAP = "HeapArray<u8>"
CONTRACTS = ("consumes", "returns", "creates", "borrows")
CELLS = tuple(product(
    CONTRACTS, ("array", "pack"), ("option", "sum"), ("direct", "relay", "rebuild"),
    ("end", "return"), ("spot", "local", "param", "join", "late")))

# main asks for a success and then for a failure. The caller also has an array
# of its own. It releases that one first, so the order shows who releases the
# other. The key is the allocation that fails.
TRACES = {
    "consumes": {
        0: "A1:3x1 A2:3x1 F1 F2 A3:3x1 A4:3x1 F3 F4",
        1: "N1:3x1 A2:3x1 A3:3x1 F2 F3",
        2: "A1:3x1 N2:3x1 F1 A3:3x1 A4:3x1 F3 F4",
        3: "A1:3x1 A2:3x1 F1 F2 N3:3x1",
        4: "A1:3x1 A2:3x1 F1 F2 A3:3x1 N4:3x1 F3"},
    "returns": {
        0: "A1:3x1 A2:3x1 F1 F2 A3:3x1 A4:3x1 F4 F3",
        1: "N1:3x1 A2:3x1 A3:3x1 F3 F2",
        2: "A1:3x1 N2:3x1 F1 A3:3x1 A4:3x1 F4 F3",
        3: "A1:3x1 A2:3x1 F1 F2 N3:3x1",
        4: "A1:3x1 A2:3x1 F1 F2 A3:3x1 N4:3x1 F3"},
    "creates": {
        0: "A1:3x1 A2:3x1 F1 F2 A3:3x1 F3",
        1: "N1:3x1 A2:3x1 F2",
        2: "A1:3x1 N2:3x1 F1 A3:3x1 F3",
        3: "A1:3x1 A2:3x1 F1 F2 N3:3x1"},
    "borrows": {
        0: "A1:3x1 A2:3x1 F2 F1 A3:3x1 A4:3x1 F4 F3",
        1: "N1:3x1 A2:3x1 A3:3x1 F3 F2",
        2: "A1:3x1 N2:3x1 F1 A3:3x1 A4:3x1 F4 F3",
        3: "A1:3x1 A2:3x1 F2 F1 N3:3x1",
        4: "A1:3x1 A2:3x1 F2 F1 A3:3x1 N4:3x1 F3"},
}

PACK = f"""struct Pack {{ data: {HEAP}, used: usize }}
fn free_pack(p: Pack) -> unit {{ let Pack {{ data, used }} = p; release_heap(data) }}
fn wrap(a: {HEAP}) -> Pack {{ Pack {{ data: a, used: usize(1) }} }}
"""
MAIN = "fn main() -> unit {\n    attempt(true);\n    attempt(false)\n}\n"
EMPTY = "fn main() -> unit { unit }\n"


def take(name, undo="", failed="unit"):
    return (f"let {name} = match try_heap_array<u8>(usize(3)) "
            f"{{ None => {{ {undo}return {failed}; }}, Some(got) => {{ got }}, }};")


def mark(name):
    """Later reads can tell this array from a new one."""
    return (f"loan_write({name}) {{ |r| let s = array_span(r); "
            "if (usize(0) < len(s)) { store(element(s, usize(0)), u8(7)) } else { unit } };")


class Form:
    def __init__(self, cell):
        self.contract, self.owned, self.answer, self.via, self.exit, self.taken = cell
        pack = self.owned == "pack"
        self.owner = "Pack" if pack else HEAP
        self.free = "free_pack" if pack else "release_heap"
        self.held = "q" if pack else "a"
        carried = {"consumes": "u32", "borrows": "u8"}.get(self.contract, self.owner)
        self.types = PACK if pack else ""
        if self.answer == "option":
            self.sum, self.bare, self.full = f"Option<{carried}>", "None", "Some"
        else:
            self.sum, self.bare, self.full = "Answer", "Bare", "With"
            self.types += f"sum Answer {{ Bare, With({carried}), }}\n"

    def none(self):
        return f"{self.sum}::{self.bare}"

    def some(self, value):
        return f"{self.sum}::{self.full}({value})"

    def body(self):
        """What the function does with its owner, for ok and otherwise."""
        free, none = self.free, self.none()
        if self.contract == "consumes":
            return (f"{free}(a);", self.some("u32(9)")), (f"{free}(a);", none)
        if self.contract == "returns":
            return (f"{free}(a);", none), ("", self.some("a"))
        if self.contract == "creates":
            got = "wrap(got)" if self.owned == "pack" else "got"
            return (take("got", failed=none) + " " + mark("got"), self.some(got)), ("", none)
        span = "p@data" if self.owned == "pack" else ""
        view = f"let s = array_span({span});" if span else ""
        first = "if (usize(0) < len(s)) { read(element(s, usize(0))) } else { u8(99) }"
        return (f"{view} let v = {first};", self.some("v")), ("", none)

    def formal(self):
        if self.contract == "creates":
            return "", ""
        if self.contract == "borrows":
            return (("p: ref<read,Pack>, ", "p, ") if self.owned == "pack"
                    else ("s: span<read,u8>, ", "s, "))
        return f"a: {self.owner}, ", "a, "

    def functions(self):
        (did, good), (undid, bad) = self.body()
        formal, actual = self.formal()
        text = f"fn act({formal}ok: bool) -> {self.sum} {{\n"
        if self.exit == "end":
            text += f"    if (ok) {{ {did} {good} }} else {{ {undid} {bad} }}\n}}\n"
        else:
            text += (f"    if (ok) {{ unit }} else {{ {undid} return {bad}; }};\n"
                     f"    {did}\n    {good}\n}}\n")
        if self.via == "direct":
            return text, "act"
        call = f"act({actual}ok)"
        if self.via == "rebuild":
            call = (f"match {call} {{ {self.bare} => {{ {self.none()} }}, "
                    f"{self.full}(k) => {{ {self.some('k')} }}, }}")
        return text + f"fn pass({formal}ok: bool) -> {self.sum} {{\n    {call}\n}}\n", "pass"

    def arms(self):
        """The caller's own array is released first in both arms."""
        never = "if (ok) { assert(false) } else { unit };"
        data = "r@data" if self.owned == "pack" else "r"
        kept = (f"let v = loan_read(k) {{ |r| let s = array_span({data}); "
                "if (usize(0) < len(s)) { read(element(s, usize(0))) } else { u8(99) } }; "
                f"assert(v == u8(7)); {self.free}(k);")
        bare, full = {
            "consumes": (never, "assert(ok); assert(k == u32(9));"),
            "returns": ("assert(ok);", f"{never} {kept}"),
            "creates": ("", f"assert(ok); {kept}"),
            "borrows": (f"{never} {self.free}({self.held});",
                        f"assert(ok); assert(k == u8(7)); {self.free}({self.held});"),
        }[self.contract]
        return f"release_heap(b); {bare}", f"release_heap(b); {full}"

    def program(self):
        text, name = self.functions()
        lines = [take("b")]
        if self.contract != "creates":
            lines = [take("a"), mark("a"), take("b", "release_heap(a); ")]
            if self.owned == "pack":
                lines.append("let q = wrap(a);")

        def call(ok):
            if self.contract == "creates":
                return f"{name}({ok})"
            if self.contract == "borrows":
                view = "r" if self.owned == "pack" else "array_span(r)"
                return f"loan_read({self.held}) {{ |r| {name}({view}, {ok}) }}"
            return f"{name}({self.held}, {ok})"

        bare, full = self.arms()
        arms = f"{self.bare} => {{ {bare} unit }}, {self.full}(k) => {{ {full} unit }},"
        result = (f"if (ok) {{ {call('true')} }} else {{ {call('false')} }}"
                  if self.taken == "join" else call("ok"))
        if self.taken == "spot":
            lines.append(f"match {result} {{ {arms} }}")
        else:
            lines.append(f"let r = {result};")
        if self.taken in ("local", "join"):
            lines.append(f"match r {{ {arms} }}")
        elif self.taken == "param":
            lent = self.contract == "borrows"
            text += (f"fn settle(r: {self.sum}, b: {HEAP}, "
                     f"{f'{self.held}: {self.owner}, ' if lent else ''}ok: bool) -> unit {{\n"
                     f"    match r {{ {arms} }}\n}}\n")
            lines.append(f"settle(r, b, {f'{self.held}, ' if lent else ''}ok)")
        elif self.taken == "late":
            lines += [f"let k = match r {{ {self.bare} => {{ {bare} return unit; }}, "
                      f"{self.full}(g) => {{ g }}, }};", f"{full} unit"]
        return (self.types + text + "fn attempt(ok: bool) -> unit {\n"
                + "".join(f"    {line}\n" for line in lines) + "}\n" + MAIN)

    def broken(self):
        """Lose, repeat or outlive one duty: (label, program, check)."""
        text = self.program()
        act, attempt = text.index("fn act("), text.index("fn attempt(")
        arms = text.index("fn settle(") if self.taken == "param" else attempt
        free, held = self.free, self.held

        def put(label, old, new, start, *codes):
            at = text.index(old, start)
            return label, text[:at] + new + text[at + len(old):], codes

        yield put("own-lost", "release_heap(b);", "", arms, SCOPE, ARMS)
        if self.contract in ("returns", "creates"):
            yield put("arm-loses", f"{free}(k);", "", arms, SCOPE)
            yield put("arm-repeats", f"{free}(k);", f"{free}(k); {free}(k);", arms, USED)
            if self.taken != "late":
                yield put("arm-ignores", f"{self.full}(k)", f"{self.full}(_)", arms, DISCARD)
            if self.taken != "spot":
                line = text.index("\n", text.index("let r = ", attempt))
                yield ("answer-lost", text[:line] + " release_heap(b); return unit;" + text[line:],
                       (SCOPE,))
        if self.contract == "returns":
            yield put("function-loses", self.some("a"), self.none(), act, SCOPE, ARMS)
            yield put("function-keeps", self.some("a"),
                      f"{{ let t = {self.some('a')}; {free}(a); t }}", act, USED)
        if self.contract == "consumes":
            yield put("function-loses", f"{free}(a);", "", act, SCOPE, ARMS)
        if self.contract in ("returns", "consumes"):
            yield put("function-repeats", f"{free}(a);", f"{free}(a); {free}(a);", act, USED)
            if self.taken != "param":
                yield put("used-after", "release_heap(b);", f"release_heap(b); {free}({held});",
                          attempt, USED)
        if self.contract == "borrows":
            yield put("one-arm-loses", f"{free}({held});", "", arms, SCOPE, ARMS)
            yield put("arm-repeats", f"{free}({held});", f"{free}({held}); {free}({held});",
                      arms, USED)


SCOPE, USED, ARMS, DISCARD = (
    "P5-SCOPE-OBLIGATION", "P3-USE-AFTER-CONSUME", "P6-AVAILABILITY-JOIN", "P6-PAYLOAD-DISCARD")
