"""More ways to use and to end the resources of tests/p2429/programs.py, with the same independent meaning.

  ("until", condition, body, one, other)   a loop that runs `body` and leaves by a break: when `condition` holds, or
                                           after n iterations. `one` and `other` are two orders of the same ends.
"""

from pathlib import Path
import random
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "p2429"))

import programs  # noqa: E402
from programs import CONDITIONS, VALUE, Leave  # noqa: E402

ENDS = "destroy", "take", "refill", "twice"
WRITES = "store", "swap", "turned", "called"


class Machine(programs.Machine):
    def block(self, steps, i, *inputs):
        for step in steps:
            if step[0] == "until":
                self.until(*step[1:], *inputs)
            else:
                super().block([step], i, *inputs)

    def until(self, condition, body, one, other, n, x, second):
        entry = set(self.live)
        for i in range(n):
            try:
                self.block(body, i, n, x, second)
            except Leave as leave:
                if leave.kind != "continue":
                    raise
            self.owns(entry)
            if CONDITIONS[condition](i, n, x):
                return self.block(one, i, n, x, second)
        self.block(other, n, n, x, second)


def simulate(steps, fails=lambda request: False):
    machine = Machine(fails)
    for inputs in programs.INPUTS:
        machine.function(steps, *inputs)
    return machine


class Source(programs.Source):
    """The same programs. `ends` and `writes` give the forms to use, in turn."""

    HEAD = programs.Source.HEAD + "".join(
        f"fn exchange_{t}(a: ref<write, {t}>, b: ref<write, {t}>) -> unit {{ swap(a, b) }}\n" for t in VALUE)

    def __init__(self, steps, name="{}{}".format, unrelated="", ends=ENDS, writes=WRITES, seed=0):
        self.ends, self.writes, self.random = ends, writes, random.Random(seed)
        super().__init__(steps, name, unrelated)

    def end(self, resource):
        form = self.random.choice(self.ends)
        if resource[0] != "node" or form == "destroy":
            return super().end(resource)
        allocation, _, pointer, domain = self.of(resource)
        type_, memory, seen = resource[2], self.fresh(), self.fresh()
        value, part, scalar = VALUE[type_]

        def take(pointer, expected):
            old, empty, slot = self.fresh(), self.fresh(), self.fresh()
            return slot, f"let {slot} = loan_exclusive_read({domain}) {{ |z| let ({old}, {empty}) = take({pointer}, z);" \
                f" let v = {part.replace('r', old)}; assert(v == {expected}); {empty} }}; "

        text = f"let {seen} = loan_read({domain}) {{ |s| let r = ref_from_ptr(read, {pointer}, s); read({part}) }}; "
        slot, step = take(pointer, seen)
        text += step
        if form != "take":
            again = self.fresh()
            text += f"let {again} = loan_read({domain}) {{ |s| initialize({slot}, {value.format(7)}, s) }}; "
            if form == "twice":
                slot, step = take(again, f"{scalar}(7)")
            else:
                slot = self.fresh()
                step = f"let {slot} = loan_exclusive_read({domain}) {{ |z| destroy({again}, z) }}; "
            text += step
        return text + f"let {memory} = erase_slot<{type_}>({slot}); deallocate({allocation}, {memory});"

    def step(self, kind, *step):
        if kind == "until":
            condition, body, one, other = step
            return f"loop (i = usize(0)) {{ if (i < n) {{ {self.block(body)} if ({condition}) {{ {self.block(one)} " \
                f"break unit; }} else {{ continue(i + usize(1)); }} }} else {{ {self.block(other)} break unit; }} }};"
        form = self.random.choice(self.writes) if kind == "write" else "store"
        if form == "store":
            return super().step(kind, *step)
        resource, value = step
        _, _, pointer, domain = self.of(resource)
        make, part, scalar = VALUE[resource[2]]
        spare, seen, given = self.fresh(), self.fresh(), self.fresh()
        call = {"swap": "swap(r, t)", "turned": "swap(t, r)", "called": f"exchange_{resource[2]}(t, r)"}[form]
        return f"let {spare} = {make.format(value)}; let {seen} = loan_read({domain}) {{ |s| " \
            f"let r = ref_from_ptr(read, {pointer}, s); read({part}) }}; loan_write({spare}) {{ |t| " \
            f"loan_read({domain}) {{ |s| let r = ref_from_ptr(write, {pointer}, s); {call} }} }}; " \
            f"let {given} = {part.replace('r', spare)}; assert({given} == {seen}); " + self.read(resource, value)


class Generator(programs.Generator):
    """A random program of both sets of forms that keeps every responsibility."""

    def __init__(self, seed):
        super().__init__(seed)
        self.steps = self.leave(self.steps, False)

    def leave(self, steps, inside):
        """Put a last run of ends into the arms that break a loop."""
        done = []
        for step in steps:
            kind, *rest = step
            if kind == "grant":
                rest[3:] = [self.leave(arm, inside) for arm in rest[3:]]
            elif kind == "if":
                rest[1:] = [self.leave(arm, inside) for arm in rest[1:]]
            elif kind == "match":
                rest = [self.leave(arm, inside) for arm in rest]
            elif kind == "loop":
                rest = [self.leave(rest[0], True)]
            done.append((kind, *rest))
        first = len(done)
        while first and done[first - 1][0] == "free":
            first -= 1
        ends = [resource for _, resource in done[first:]]
        if inside or not ends or self.random.random() < .3:
            return done
        nodes = [resource for resource in ends if resource[0] == "node"]
        body = [("read", self.random.choice(nodes))] if nodes else []
        if self.random.random() < .5:
            raw = "raw", next(self.ids), "u8"
            body.append(("grant", raw, [], 1, [], [("free", raw)]))
        if nodes and self.random.random() < .5:
            body.append(("write", self.random.choice(nodes), self.random.randrange(1, 9)))
        return done[:first] + [("until", self.random.choice(list(CONDITIONS)), body,
                                *([("free", r) for r in self.ends(ends)] for _ in range(2)))]
