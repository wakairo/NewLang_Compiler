"""Programs that request memory, as data: their meaning, their source and a random generator.

A program is a list of steps. A resource is ("raw", id, type), ("node", id, type, domain) or ("domain", id).

  ("domain", d)                          begin a Domain
  ("grant", r, own, value, none, some)   request memory; `some` owns r and the Domains in `own`
  ("read", r), ("write", r, value)       use a node through its ptr
  ("free", r)                            end r
  ("if", condition, yes, no), ("match", a, b), ("loop", body)   the loop runs n times
  ("call", steps)                        the same steps in a function of their own
  ("exit", condition, kind, ends)        end `ends`, then return, break or continue
"""

import itertools
import random

# How to make a value of a target, what to read of it and the type of that.
VALUE = {
    "u8": ("u8({})", "r", "u8"),
    "usize": ("usize({})", "r", "usize"),
    "Node": ("Node {{ p: u8({}), q: usize(3) }}", "r@p", "u8"),
}
CONDITIONS = {
    "x < u8(3)": lambda i, n, x: x < 3,
    "n < usize(2)": lambda i, n, x: n < 2,
    "x == u8(0)": lambda i, n, x: x == 0,
    "i == usize(1)": lambda i, n, x: i == 1,
    "i < usize(1)": lambda i, n, x: i < 1,
}
INPUTS = tuple(itertools.product((0, 1, 3), (0, 5), (False, True)))


class Broken(Exception):
    """The program breaks a responsibility on this path."""


class Leave(Exception):
    def __init__(self, kind):
        super().__init__(kind)
        self.kind = kind


class Machine:
    """What the source means. `fails(q)` says if request q gets no memory.

    The trace has "A" and "N" for a request with and without memory, and "F" for a release. The number is that of
    the request, so a release also names where its memory came from."""

    def __init__(self, fails):
        self.fails, self.live, self.trace, self.requests = fails, {}, [], 0

    def function(self, steps, *inputs):
        entry = set(self.live)
        try:
            self.block(steps, 0, *inputs)
        except Leave as leave:
            if leave.kind != "return":
                raise
        self.owns(entry)

    def owns(self, expected):
        if set(self.live) != expected:
            raise Broken("the live resources differ")

    def end(self, resource):
        if resource not in self.live:
            raise Broken("already ended")
        if resource[0] == "domain":
            if any(other[0] == "node" and other[3] == resource[1] for other in self.live):
                raise Broken("a node outlives its Domain")
        elif resource[0] == "node" and ("domain", resource[3]) not in self.live:
            raise Broken("the Domain has ended")
        request = self.live.pop(resource)
        if request:
            self.trace.append(f"F{request}")

    def block(self, steps, i, *inputs):
        n, x, second = inputs
        for kind, *step in steps:
            if kind == "domain":
                self.live[step[0]] = 0
            elif kind in ("read", "write"):
                if step[0] not in self.live:
                    raise Broken("use after the end")
            elif kind == "free":
                self.end(step[0])
            elif kind == "grant":
                resource, own, _, none, some = step
                self.requests += 1
                request = self.requests
                if self.fails(request):
                    self.trace.append(f"N{request}")
                    self.block(none, i, *inputs)
                    continue
                self.trace.append(f"A{request}")
                self.live |= {resource: request} | dict.fromkeys(own, 0)
                self.block(some, i, *inputs)
                if any(name in self.live for name in (resource, *own)):
                    raise Broken("the arm leaves a resource")
            elif kind == "if":
                self.block(step[1] if CONDITIONS[step[0]](i, n, x) else step[2], i, *inputs)
            elif kind == "match":
                self.block(step[1] if second else step[0], i, *inputs)
            elif kind == "call":
                self.function(step[0], *inputs)
            elif kind == "loop":
                self.loop(step[0], *inputs)
            elif CONDITIONS[step[0]](i, n, x):
                self.block([("free", resource) for resource in step[2]], i, *inputs)
                raise Leave(step[1])

    def loop(self, body, n, x, second):
        entry = set(self.live)
        for i in range(n):
            try:
                self.block(body, i, n, x, second)
            except Leave as leave:
                if leave.kind == "return":
                    raise
                self.owns(entry)
                if leave.kind == "break":
                    break
            self.owns(entry)


def simulate(steps, fails=lambda request: False):
    machine = Machine(fails)
    for inputs in INPUTS:
        machine.function(steps, *inputs)
    return machine


def failures(count):
    """Each request in turn: only that one fails, and that one and all later ones."""
    for k in range(1, count + 1):
        yield k, False, lambda request, k=k: request == k
        yield k, True, lambda request, k=k: request >= k


class Source:
    HEAD = "struct Node { p: u8, q: usize }\nsum Way { A, B(u8) }\n"

    def __init__(self, steps, name="{}{}".format, unrelated=""):
        self.count, self.name, self.functions, self.result = itertools.count(), name, [], "u8(9)"
        body = self.block(steps)
        self.text = f"{self.HEAD}{unrelated}{''.join(self.functions)}" \
            f"fn f(n: usize, x: u8, w: Way) -> u8 {{ {body} u8(1) }}\n" + "fn main() -> unit { " + " ".join(
                f"let o{k} = f(usize({n}), u8({x}), {'Way::B(u8(1))' if second else 'Way::A'});"
                for k, (n, x, second) in enumerate(INPUTS)) + " unit }\n"

    def block(self, steps):
        return " ".join(self.step(*step) for step in steps)

    def fresh(self):
        return self.name("t", next(self.count))

    def of(self, resource):
        """names: allocation, storage, ptr, Domain"""
        domain = resource[3] if resource[0] == "node" else resource[1]
        return (*(self.name(letter, resource[1]) for letter in "arp"), self.name("d", domain))

    def end(self, resource):
        allocation, storage, pointer, domain = self.of(resource)
        if resource[0] == "domain":
            return f"finalize_domain({domain});"
        if resource[0] == "raw":
            return f"deallocate({allocation}, {storage});"
        slot, memory = self.fresh(), self.fresh()
        return f"let {slot} = loan_exclusive_read({domain}) {{ |z| destroy({pointer}, z) }}; " \
            f"let {memory} = erase_slot<{resource[2]}>({slot}); deallocate({allocation}, {memory});"

    def read(self, resource, expected=None):
        _, _, pointer, domain = self.of(resource)
        value, (_, part, type_) = self.fresh(), VALUE[resource[2]]
        return f"let {value} = loan_read({domain}) {{ |s| let r = ref_from_ptr(read, {pointer}, s); " \
            f"read({part}) }};" + (f" assert({value} == {type_}({expected}));" if expected is not None else "")

    def grant(self, resource, own, value, none, some):
        allocation, storage, pointer, domain = self.of(resource)
        grant, type_ = self.fresh(), resource[2]
        start = f"let OneBacking {{ allocation, raw }} = {grant}; let {allocation} = allocation; "
        if resource[0] == "raw":
            start += f"let {storage} = raw;"
        else:
            slot = self.fresh()
            start += f"let {slot} = into_slot<{type_}>(raw); {self.block([('domain', d) for d in own])} " \
                f"let {pointer} = loan_read({domain}) {{ |s| " \
                f"initialize({slot}, {VALUE[type_][0].format(value)}, s) }}; " + self.read(resource, value)
        return f"match try_allocate_one<{type_}>() {{ None => {{ {self.block(none)} unit }}, " \
            f"Some({grant}) => {{ {start} {self.block(some)} unit }}, }};"

    def step(self, kind, *step):
        if kind == "domain":
            return f"let {self.of(step[0])[3]} = lifetime_domain();"
        if kind == "free":
            return self.end(step[0])
        if kind == "read":
            return self.read(step[0])
        if kind == "write":
            _, _, pointer, domain = self.of(step[0])
            return f"loan_read({domain}) {{ |s| let r = ref_from_ptr(write, {pointer}, s); " \
                f"store(r, {VALUE[step[0][2]][0].format(step[1])}) }}; " + self.read(*step)
        if kind == "grant":
            return self.grant(*step)
        if kind == "if":
            return f"if ({step[0]}) {{ {self.block(step[1])} unit }} else {{ {self.block(step[2])} unit }};"
        if kind == "match":
            way = self.fresh()
            return f"let {way} = w; match {way} {{ A => {{ {self.block(step[0])} unit }}, " \
                f"B(v) => {{ {self.block(step[1])} unit }}, }};"
        if kind == "loop":
            return f"loop (i = usize(0)) {{ if (i < n) {{ {self.block(step[0])} continue(i + usize(1)); }} " \
                "else { break unit; } };"
        if kind == "call":
            function, result, self.result = self.fresh(), self.result, "unit"
            self.functions.append(f"fn {function}(n: usize, x: u8, w: Way) -> unit {{ {self.block(step[0])} unit }}\n")
            self.result = result
            return f"{function}(n, x, w);"
        leave = {"return": f"return {self.result};", "break": "break unit;",
                 "continue": "continue(i + usize(1));"}[step[1]]
        return f"if ({step[0]}) {{ {self.block([('free', r) for r in step[2]])} {leave} }} else {{ unit }};"


class Generator:
    """A random program that keeps every responsibility."""

    def __init__(self, seed):
        self.random, self.ids, self.size = random.Random(seed), itertools.count(), 0
        self.steps = self.block(set(), set(), self.random.choice((2, 3, 4)), None)

    def ends(self, resources):
        """One of the valid orders: a Domain ends after its nodes."""
        left, order = sorted(resources, key=str), []
        while left:
            free = [r for r in left if r[0] != "domain" or not any(o[0] == "node" and o[3] == r[1] for o in left)]
            order.append(self.random.choice(free))
            left.remove(order[-1])
        return order

    def some_of(self, duty, live):
        chosen = {r for r in sorted(duty, key=str) if self.random.random() < .35}
        for domain in [r for r in chosen if r[0] == "domain"]:
            nodes = {r for r in live if r[0] == "node" and r[3] == domain[1]}
            if nodes <= duty:
                chosen |= nodes
            else:
                chosen.discard(domain)
        return chosen

    def condition(self, entry):
        return self.random.choice(list(CONDITIONS)[:3 if entry is None else 5])

    def block(self, live, duty, depth, entry):
        """Steps that end exactly `duty` of `live`. `entry` is what lived when the loop around them began."""
        live, duty, steps = set(live), set(duty), []
        for _ in range(self.random.randrange(1, 4)):
            self.size += 1
            choice = self.random.randrange(12 if depth and self.size < 40 else 3)
            nodes = sorted(r for r in live if r[0] == "node")
            ended = self.some_of(duty, live) if choice in (2, 4, 5, 6, 7, 8, 9) else set()
            if choice == 0 and nodes:
                steps.append(("read", self.random.choice(nodes)))
            elif choice == 1 and nodes:
                steps.append(("write", self.random.choice(nodes), self.random.randrange(1, 9)))
            elif choice == 2:
                steps += [("free", r) for r in self.ends(ended)]
            elif choice == 3:
                domain = "domain", next(self.ids)
                steps.append(("domain", domain))
                live.add(domain)
                duty.add(domain)
            elif 4 <= choice <= 7:
                steps.append(self.grant(live, ended, depth, entry))
            elif choice in (8, 9):
                arms = [self.block(live, ended, depth - 1, entry) for _ in range(2)]
                steps.append(("if", self.condition(entry), *arms) if choice == 8 else ("match", *arms))
            elif choice == 10 and entry is None:
                steps.append(("loop", self.block(live, set(), depth - 1, frozenset(live))))
            elif choice == 11:
                kind = self.random.choice(("return", "break", "continue") if entry is not None else ("return",))
                steps.append(("exit", self.condition(entry), kind,
                              self.ends(live if kind == "return" else live - entry)))
            live -= ended
            duty -= ended
        return steps + [("free", r) for r in self.ends(duty)]

    def grant(self, live, ended, depth, entry):
        number, type_, own = next(self.ids), self.random.choice(list(VALUE)), []
        domains = sorted(r for r in live - ended if r[0] == "domain")
        if self.random.randrange(3) == 0:
            resource = "raw", number, type_
        elif domains and self.random.random() < .6:
            resource = "node", number, type_, self.random.choice(domains)[1]
        else:
            own = [("domain", next(self.ids))]
            resource = "node", number, type_, own[0][1]
        new = {resource, *own}
        return ("grant", resource, own, self.random.randrange(1, 9), self.block(live, ended, depth - 1, entry),
                self.block(live | new, ended | new, depth - 1, entry))
