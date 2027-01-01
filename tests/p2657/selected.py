"""An owner that an IF selects is one value after it, whatever follows.

The programs select between owners in many places and then go on in many ways.
Each good one runs with every one of its first allocations failing in turn,
and each bad one breaks one duty of the same program."""
import os
from pathlib import Path
import random
import re
import subprocess
import sys
import tempfile

TRACE = Path(__file__).parent.parent / "p2507" / "trace.c"
PRELUDE = '''struct Letter { seal: u8, mark: u8 }
struct Claim { root: ptr<Letter>, room: Allocation, rule: LifetimeDomain, tag: u8 }
sum Cabinet { Vacant, REFUSED Sealed(Claim), }
fn shut(c: Claim) -> u8 {
    let Claim { root, room, rule, tag } = c;
    let old = loan_read(rule) { |s| let r = ref_from_ptr(read, root, s); read(r@seal) };
    let empty = loan_exclusive_read(rule) { |e| destroy(root, e) };
    let raw = erase_slot<Letter>(empty); finalize_domain(rule); deallocate(room, raw); old
}
fn open(v: u8) -> Cabinet {
    match try_allocate_one<Letter>() {
        None => { FAILED },
        Some(grant) => {
            let OneBacking { allocation: room, raw } = grant; let place = into_slot<Letter>(raw); let rule = lifetime_domain();
            let root = loan_read(rule) { |s| initialize(place, Letter { seal: v, mark: v }, s) };
            Cabinet::Sealed(Claim { root: root, room: room, rule: rule, tag: v })
        },
    }
}
fn relay(c: Cabinet) -> Cabinet { c }
struct Count { n: u8, m: u8 }
'''
THREE = (PRELUDE.replace("REFUSED", "Refused(u8),").replace("FAILED", "Cabinet::Refused(v)")
         + "fn close(c: Cabinet) -> u8 { match c { Vacant => { u8(0) }, Refused(n) => { n }, Sealed(k) => { shut(k) }, } }\n")
TWO = (PRELUDE.replace("REFUSED ", "").replace("FAILED", "Cabinet::Vacant")
       + "fn close(c: Cabinet) -> u8 { match c { Vacant => { u8(0) }, Sealed(k) => { shut(k) }, } }\n")
MAIN = "\nfn main() -> unit {{ {} unit }}\n"
OPEN = "let Claim { root: kr, room: ko, rule: kd, tag: kt } = k; "
SHUT = "shut(Claim { root: kr, room: ko, rule: kd, tag: kt })"


def read_old(pointer):
    return (f"let o = loan_read(kd) {{ |s| let r = ref_from_ptr(read, {pointer}, s); "
            "read(r@seal) }; ")


def split(name):
    return (f"let Claim {{ root: {name}r, room: {name}o, rule: {name}d, tag: {name}t }} = {name}0; "
            f"let {name} = Claim {{ root: {name}r, room: {name}o, rule: {name}d, tag: {name}t }}; ")


def two(body):
    """Two owners `a` and `b`, with the pointers `ar` and `br` from before."""
    return ("match open(u8(2)) { Vacant => { u8(0) }, Sealed(a0) => { " + split("a")
            + "match open(u8(200)) { Vacant => { shut(a) }, Sealed(b0) => { " + split("b")
            + body + " }, } }, }")


def one(body):
    return "match open(u8(2)) { Vacant => { u8(0) }, Sealed(a0) => { " + split("a") + body + " }, }"


PICK = "let k = if (p == u8(1)) { let x = shut(b); a } else { let x = shut(a); b }; "
VACANT = ("let w = if (p == u8(1)) { Cabinet::Sealed(a) } else { let x = shut(a); Cabinet::Vacant }; "
          "match w { Vacant => { u8(0) }, Sealed(k) => { ")
HAND = (
    ("bare", two(PICK + OPEN + read_old("kr") + SHUT), None),
    ("old pointer", two(PICK + OPEN + read_old("ar") + SHUT), "P3-STALE-POINTER"),
    # Only one owner can be selected, so it is still that owner.
    ("same owner", one("let k = if (p == u8(1)) { a } else { a }; " + OPEN + read_old("ar") + SHUT), None),
    ("owner or none", one(VACANT + OPEN + read_old("ar") + SHUT + " }, }"), None),
    ("parts of two", two(
        "let j = if (q == u8(1)) { let y = u8(1); a } else { let y = u8(2); a }; "
        "let Claim { root: kr, room: ko, rule: kd, tag: kt } = j; "
        "let Claim { root: lr, room: lo, rule: ld, tag: lt } = b; "
        "let x = shut(Claim { root: kr, room: ko, rule: ld, tag: kt }); "
        "shut(Claim { root: lr, room: lo, rule: kd, tag: lt })"), "ALLOCATED-DOMAIN-MISMATCH"),
    ("initialized again before it ended", two(
        "let k = if (p == u8(1)) { let x = shut(b); a } else { let Claim { root: kr, room: ko, rule: kd, tag: kt } = a; "
        "let e = loan_exclusive_read(kd) { |w| destroy(kr, w) }; "
        "let n = loan_read(kd) { |s| initialize(e, Letter { seal: u8(1), mark: u8(1) }, s) }; "
        "let x = shut(Claim { root: n, room: ko, rule: kd, tag: kt }); b }; shut(k)"), None),
    ("not ended", two("let k = if (p == u8(1)) { a } else { let x = shut(a); b }; shut(k)"),
     "P6-AVAILABILITY-JOIN"),
    # Section 18.1e defers a selection of an owner that the arm made or changed.
    ("rebuilt in the arm", two(
        "let k = if (p == u8(1)) { let x = shut(b); let Claim { root: kr, room: ko, rule: kd, tag: kt } = a; "
        "Claim { root: kr, room: ko, rule: kd, tag: u8(9) } } else { let x = shut(a); b }; shut(k)"),
     "OWNER-SELECT-DEFERRED"),
    ("made in the arm",
     "let a = open(u8(5)); let k = if (p < u8(3)) { a } else { let x = close(a); open(u8(6)) }; close(k)",
     "OWNER-SELECT-DEFERRED"),
)


# One owner goes through a match or through one arm of an IF, and changes there.
TAKE = "let Claim { root, room, rule, tag } = z; "
EMPTY = TAKE + "let e = loan_exclusive_read(rule) { |w| destroy(root, w) }; "
AGAIN = EMPTY + "let raw = erase_slot<Letter>(e); let slot = into_slot<Letter>(raw); "
NEW = "let n = loan_read({}) {{ |s| initialize({}, Letter {{ seal: u8(1), mark: u8(1) }}, s) }}; "
PASSES = {
    "as it is": "Cabinet::Sealed(z)",
    "written": TAKE + "loan_read(rule) { |s| let w = ref_from_ptr(write, root, s); store(w@seal, u8(1)) }; "
               "Cabinet::Sealed(Claim { root: root, room: room, rule: rule, tag: tag })",
    "a new slot": AGAIN + NEW.format("rule", "slot")
                  + "Cabinet::Sealed(Claim { root: n, room: room, rule: rule, tag: tag })",
    "a new Domain": AGAIN + "finalize_domain(rule); let fresh = lifetime_domain(); " + NEW.format("fresh", "slot")
                    + "Cabinet::Sealed(Claim { root: n, room: room, rule: fresh, tag: tag })",
}
TAKEN = "match %s { Vacant => { Cabinet::Vacant }, Sealed(z) => { %s }, }"
PICKED = "if (p == u8(1)) { %s } else { let x = shut(z); Cabinet::Vacant }"
PLACES = (
    ("in a function", "fn step(k: Cabinet) -> Cabinet { " + TAKEN % ("k", "%s") + " }", "close(step(open(u8(2))))"),
    ("in place", "", "let k = open(u8(2)); let j = " + TAKEN % ("k", "%s") + "; close(j)"),
    ("on a result", "", "let j = " + TAKEN % ("open(u8(2))", "%s") + "; close(j)"),
    ("in an arm", "", "match open(u8(2)) { Vacant => { u8(0) }, Sealed(z) => { let j = " + PICKED + "; close(j) }, }"),
    ("in an arm of a function", "fn step(z: Claim, p: u8) -> Cabinet { " + PICKED + " }",
     "match open(u8(2)) { Vacant => { u8(0) }, Sealed(z) => { close(step(z, p)) }, }"),
    ("in an arm in a match", "fn step(k: Cabinet, p: u8) -> Cabinet { " + TAKEN % ("k", PICKED) + " }",
     "close(step(open(u8(2)), p))"),
)
# A match refuses these today, whoever gives the owner.
REFUSED_IN_MATCH = ("a new slot", "a new Domain")
# The definition uses the members of its formal as one owner. Every call has to give one.
CROSSED = ("fn step(z: Claim, p: u8) -> Cabinet { " + PICKED % PASSES["a new slot"] + " }",
           "let Claim { root: ar, room: ao, rule: ad, tag: at } = a0; "
           "let Claim { root: br, room: bo, rule: bd, tag: bt } = b0; "
           "let x = close(step(Claim { root: ar, room: %s, rule: %s, tag: at }, p)); "
           "close(step(Claim { root: br, room: %s, rule: %s, tag: bt }, p))")


def one_owner():
    """(name, program without main, code) for each way through and each place."""
    for passed, body in PASSES.items():
        for place, step, text in PLACES:
            if passed in REFUSED_IN_MATCH and place not in ("in an arm", "in an arm of a function"):
                continue
            step, text = (step.replace("%s", body), text.replace("%s", body))
            yield f"{passed} {place}", f"{step}\nfn f(p: u8, q: u8) -> u8 {{ {text} }}", None
    for name, given, code in (("whole", ("ao", "ad", "bo", "bd"), None),
                              ("Allocation", ("bo", "ad", "ao", "bd"), "P4-ALLOCATION-MISMATCH"),
                              ("Domain", ("ao", "bd", "bo", "ad"), "P3-DOMAIN-MISMATCH")):
        step, text = CROSSED
        yield (f"crossed {name}", f"{step}\nfn f(p: u8, q: u8) -> u8 {{ match open(u8(2)) {{ Vacant => {{ u8(0) }}, "
               f"Sealed(a0) => {{ match open(u8(3)) {{ Vacant => {{ shut(a0) }}, Sealed(b0) => {{ {text % given} }}, "
               "} }, } }", code)


class Program:
    """A random chain of selections between owners that are all ended."""

    def __init__(self, seed):
        self.random = random.Random(seed)
        self.names, self.functions, self.broken = 0, [], False
        self.fault = self.random.choice((None, None, "leak", "twice", "stale", "drop"))
        self.counted = self.random.random() < .5
        text, results = self.body()
        result = results[0] if results else "u8(0)"
        if self.counted:
            text = "let cnt = Count { n: u8(0), m: u8(1) }; " + text
            result = f"if (loan_read(cnt) {{ |w| read(w@n) }} < u8(9)) {{ {result} }} else {{ u8(1) }}"
        if self.random.random() < .3:
            text = ("loop (i = u8(0)) { if (i < u8(3)) { let p = i; " + text + f"let t = {result}; "
                    "continue(i + u8(1)); } else { break i; } }")
            parameters = "p0: u8, q: u8"
        else:
            text += result
            parameters = "p: u8, q: u8"
        calls = " ".join(f"let m{i}{j} = f(u8({i}), u8({j}));" for i in (0, 1, 4) for j in (0, 2, 5))
        self.text = (THREE + "\n".join(self.functions) + f"\nfn f({parameters}) -> u8 {{ {text} }}"
                     + MAIN.format(calls))

    def name(self, prefix="v"):
        self.names += 1
        return f"{prefix}{self.names}"

    def condition(self):
        return self.random.choice((
            "p == u8(1)", "q < u8(3)", "p < q", "{ let c0 = p; c0 } == q",
            "p == u8(1) && q == u8(2)", "q == u8(0) || p < u8(2)"))

    def between(self):
        text = self.random.choice((
            "", "", f"let {self.name('z')} = u8(1); ",
            f"let {self.name('z')} = if (p < u8(4)) {{ u8(1) }} else {{ u8(2) }}; "))
        if self.counted and self.random.random() < .5:
            text += (f"loan_write(cnt) {{ |w| store(w@{self.random.choice('nm')}, "
                     f"u8({self.random.randrange(9)})) }}; ")
        return text

    def end(self, owner):
        return f"let {self.name('d')} = close({owner}); "

    def breaks(self, fault):
        if self.fault != fault or self.broken:
            return False
        self.broken = True
        return True

    def select(self, x, y):
        if y is None:
            empty = self.random.choice(("Vacant", "Refused(u8(7))"))
            arms = [self.between() + x, self.end(x) + self.between() + "Cabinet::" + empty]
        else:
            arms = [self.between() + self.end(y) + self.between() + x, self.end(x) + y]
        self.random.shuffle(arms)
        if y is not None:
            if self.breaks("leak"):
                arms = [x, self.end(x) + y]
            if self.breaks("twice"):
                arms[1] = self.end(x) + x
            if self.fault is None and self.random.random() < .2:
                arms[1] = (f"if ({self.condition()}) {{ {arms[1]} }} else "
                           f"{{ {self.end(y)}{x} }}")
        return f"if ({self.condition()}) {{ {arms[0]} }} else {{ {arms[1]} }}"

    def body(self):
        owners, text = [], ""
        for _ in range(self.random.randrange(1, 5)):
            step = self.random.random()
            text += self.between()
            if step < .25 or not owners:
                owner = self.name()
                text += f"let {owner} = open(u8({self.random.randrange(1, 200)})); "
                owners.append(owner)
            elif step < .8:
                self.random.shuffle(owners)
                x = owners.pop()
                y = owners.pop() if owners and self.random.random() < .8 else None
                if self.random.random() < .35:
                    helper, counted, self.counted = self.name("pick"), self.counted, False
                    second = "" if y is None else ", b: Cabinet"
                    chosen = self.select("a", None if y is None else "b")
                    self.functions.append(f"fn {helper}(a: Cabinet{second}, p: u8, q: u8) -> Cabinet {{ {chosen} }}")
                    self.counted = counted
                    chosen = f"{helper}({x}{'' if y is None else ', ' + y}, p, q)"
                else:
                    chosen = self.select(x, y)
                if self.random.random() < .2:
                    chosen = f"relay({chosen})"
                owner = self.name()
                text += f"let {owner} = {chosen}; "
                owners.append(owner)
                if self.breaks("stale"):
                    text += self.end(x)
            else:
                text += self.end(owners.pop(self.random.randrange(len(owners))))
        self.random.shuffle(owners)
        if owners and self.breaks("drop"):
            owners.pop()
        results = []
        for owner in owners:
            result = self.name("d")
            text += f"let {result} = close({owner}); "
            results.append(result)
        return text, results


FAULTS = {"leak": "P6-AVAILABILITY-JOIN", "twice": "P3-USE-AFTER-CONSUME",
          "stale": "P3-USE-AFTER-CONSUME", "drop": "P5-SCOPE-OBLIGATION"}


def invoke(*argv, env=None):
    return subprocess.run(argv, capture_output=True, text=True, env=env, timeout=60)


def balanced(trace):
    """Everything that was allocated is freed once."""
    made = sorted(re.findall(r"A(\d+):", trace))
    return made == sorted(re.findall(r"F(\d+)", trace))


def check(compiler, cc, flags, output, name, text, code, runs):
    source, generated = output / "case.nl", output / "case.c"
    source.write_text(text)
    for entry in (("--check",), ("--emit-c17-to", generated)):
        result = invoke(compiler, *entry, source)
        if (result.returncode != (3 if code else 0)
                or code and f"[{code}]" not in result.stderr):
            raise SystemExit(f"{name} {entry[0]}: expected {code}, got {result}\n{text}")
    if code or not runs:
        return
    binary = output / "case"
    result = invoke(cc, *flags, generated, TRACE,
                    "-Wl,--wrap=malloc,--wrap=calloc,--wrap=free", "-o", binary)
    if result.returncode:
        raise SystemExit(f"{name}: {result.stderr}\n{text}")
    for failed in range(runs):
        result = invoke(binary, env=dict(os.environ, P2507_FAIL=str(failed)))
        if result.returncode or result.stderr or not balanced(result.stdout):
            raise SystemExit(f"{name} allocation {failed}: {result}\n{text}")


def library(compiler, cc, flags, output, name, text, code):
    source, generated = output / "library.nl", output / "library.c"
    source.write_text(text + "\nexport(c) fn run(p: u8, q: u8) -> u8 { f(p, q) }\n")
    result = invoke(compiler, "--emit-c-library", output / "library", source)
    if (result.returncode != (3 if code else 0)
            or code and f"[{code}]" not in result.stderr):
        raise SystemExit(f"{name} library: expected {code}, got {result}\n{text}")
    if code:
        return
    binary = output / "library-run"
    (output / "driver.c").write_text(
        '#include "library.h"\nint main(void) { (void)run(1, 1); (void)run(2, 1); return 0; }\n')
    result = invoke(cc, *flags, generated, output / "driver.c", TRACE,
                    "-Wl,--wrap=malloc,--wrap=calloc,--wrap=free", "-o", binary)
    if result.returncode:
        raise SystemExit(f"{name} library: {result.stderr}\n{text}")
    for failed in range(4):
        result = invoke(binary, env=dict(os.environ, P2507_FAIL=str(failed)))
        if result.returncode or result.stderr or not balanced(result.stdout):
            raise SystemExit(f"{name} library allocation {failed}: {result}\n{text}")


def stacked(count):
    """`count` selected owners that are all alive at once."""
    text = ""
    for i in range(count):
        text += (f"let a{i} = open(u8({i})); let b{i} = open(u8(9)); let k{i} = if (p < u8({i})) "
                 f"{{ let x{i} = close(b{i}); a{i} }} else {{ let y{i} = close(a{i}); b{i} }}; ")
    return text + "".join(f"let r{i} = close(k{i}); " for i in range(count)) + "r0"


def main():
    compiler, cc = sys.argv[1:3]
    sanitizer = sys.argv[3] if len(sys.argv) > 3 else "none"
    flags = ["-std=c17", "-O1", "-Wall", "-Wextra", "-Werror"]
    if sanitizer != "none":
        flags += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"]
    call = MAIN.format("let x = f(u8(1), u8(1)); let y = f(u8(2), u8(1));")
    with tempfile.TemporaryDirectory() as name:
        output = Path(name)
        programs = [(case, f"fn f(p: u8, q: u8) -> u8 {{ {body} }}", code) for case, body, code in HAND]
        for case, body, code in (*programs, *one_owner()):
            text = TWO + body
            check(compiler, cc, flags, output, case, text + call, code, 4)
            # No caller gives a library entry the values that decide the selection.
            library(compiler, cc, flags, output, case, text, code)
        check(compiler, cc, flags, output, "stacked",
              THREE + f"fn f(p: u8, q: u8) -> u8 {{ {stacked(8)} }}" + call, None, 3)
        for seed in range(160):
            program = Program(seed)
            check(compiler, cc, flags, output, f"seed {seed}", program.text,
                  FAULTS[program.fault] if program.broken else None, 3 if seed < 40 else 0)


if __name__ == "__main__":
    main()
