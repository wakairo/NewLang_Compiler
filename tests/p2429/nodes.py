"""Self-referential nodes of any shape: random programs, what they mean and their source.

A shape is a struct with links (`Option<ptr<Node>>`) and other fields in any order and with any names. A program is a
list of steps. Nodes, Domains and steps have numbers. `Machine` runs a program on plain tables and says what each read
gives, which requests and releases happen in which order, and which rule a broken program breaks. It knows nothing of
the compiler.

  ("grant", node, own, values, none, some)  request a node and make it; `own` is a Domain that begins with it, or None
  ("link", place, field, node or None)      store a link; a place is (node, hops), a hop is (field, node of the Domain)
  ("copy", place, field, node, field)       store the link that another field has, without following it
  ("whole", node, node)                     store a copy of the whole first node in the second
  ("set", place, field, value)              store another field
  ("see", number, place, field)             read another field, or read if a link is None
  ("free", node), ("finalize", domain)
  ("match", place, field, name, domain, none, some)  match a link; in `some`, `name` is one more name for its target
  ("if", yes, no), ("loop", body)           the condition is `x < u8(1)`; the loop runs twice
"""

import itertools
import random

INPUTS = 0, 1
BASIC = ("u8", 200), ("u16", 60000), ("usize", 1 << 40), ("bool", 2)
NAMES = "next", "prev", "payload", "child", "spare", "value", "live", "left", "tag", "a", "p", "size", "node"


class Broken(Exception):
    """The program breaks a rule on this path."""


class Shape:
    def __init__(self, links, others, order=None, name="Node", names=NAMES):
        """`others` are type names. `order` permutes the fields: first the links, then the others."""
        kinds = ["link"] * links + list(others)
        order = order or range(len(kinds))
        self.name = name
        self.fields = {names[k]: kinds[k] for k in order}
        self.links = [f for f, kind in self.fields.items() if kind == "link"]
        self.others = [f for f, kind in self.fields.items() if kind != "link"]

    def value(self, chooser, field):
        return chooser.randrange(dict(BASIC)[self.fields[field]])

    def text(self, field, value):
        if self.fields[field] == "link":
            option = f"Option<ptr<{self.name}>>"
            return f"{option}::None" if value is None else f"{option}::Some({value})"
        return str(bool(value)).lower() if self.fields[field] == "bool" else f"{self.fields[field]}({value})"

    def declaration(self):
        fields = ", ".join(f"{f}: {f'Option<ptr<{self.name}>>' if kind == 'link' else kind}"
                           for f, kind in self.fields.items())
        return f"struct {self.name} {{ {fields} }}\n"


class Machine:
    """`fails(q)` says if request q gets no memory. `seen` has the value of each read."""

    def __init__(self, steps, x, fails=lambda request: False):
        self.x, self.fails, self.requests, self.trace, self.seen = x, fails, 0, [], {}
        self.nodes, self.domains, self.made, self.same = {}, set(), {}, {}
        self.block(steps)
        if self.nodes or self.domains:
            raise Broken("leak")

    def at(self, place):
        node, hops = place
        for field, by in hops:
            self.use(node)
            node = self.nodes[node][2][field]
            if node is None:
                raise Broken("none")
            if node not in self.nodes:
                raise Broken("stale")
            if by is not None and self.nodes[node][1] != self.made[by]:
                raise Broken("domain")
        self.use(node)
        return self.nodes[node][2]

    def use(self, node):
        if node not in self.nodes:
            raise Broken("stale")

    def block(self, steps):
        for step in steps:
            getattr(self, "do_" + step[0])(*step[1:])

    def do_grant(self, node, own, domain, values, none, some):
        self.requests += 1
        request = self.requests
        if self.fails(request):
            self.trace.append(f"N{request}")
            return self.block(none)
        self.trace.append(f"A{request}")
        if own:
            self.domains.add(domain)
        if domain not in self.domains:
            raise Broken("domain")
        self.nodes[node], self.made[node] = (request, domain, dict(values)), domain
        return self.block(some)

    def do_link(self, place, field, node):
        self.at(place)[field] = self.same.get(node, node)

    def do_copy(self, place, field, node, source):
        value = self.at((node, ()))[source]
        self.at(place)[field] = value

    def do_whole(self, source, node):
        self.at((node, ())).update(self.at((source, ())))

    def do_set(self, place, field, value):
        self.at(place)[field] = value

    def do_see(self, number, place, field, is_link):
        value = self.at(place)[field]
        self.seen.setdefault(number, set()).add(value is None if is_link else value)

    def do_free(self, node):
        self.use(node)
        self.trace.append(f"F{self.nodes.pop(node)[0]}")

    def do_finalize(self, domain):
        if any(node[1] == domain for node in self.nodes.values()):
            raise Broken("early")
        self.domains.remove(domain)

    def do_match(self, place, field, node, _, none, some):
        target = self.at(place)[field]
        if target is None:
            return self.block(none)
        if target in self.nodes:
            self.nodes[node], self.made[node], self.same[node] = self.nodes[target], self.made[target], target
        self.block(some)
        self.nodes.pop(node, None)
        return None

    def do_if(self, yes, no):
        self.block(yes if self.x < 1 else no)

    def do_loop(self, body):
        self.block(body)
        self.block(body)


def failures(count):
    yield 0, False, lambda request: False
    for k in range(1, count + 1):
        yield k, False, lambda request, k=k: request == k
        yield k, True, lambda request, k=k: request >= k


def runs(steps):
    """Every input with every allocation failure: (x, failing request, later ones too, machine)"""
    for x in INPUTS:
        for k, later, fails in failures(Machine(steps, x).requests):
            yield x, k, later, Machine(steps, x, fails)


def trace(steps, around=0, fails=lambda request: False):
    """The requests and releases of the whole program: every input in turn, inside `around` other requests"""
    events, requests = [], 0
    for x in INPUTS:
        outer = []
        for _ in range(around):
            requests += 1
            if fails(requests):
                events.append(f"N{requests}")
                break
            events.append(f"A{requests}")
            outer.append(requests)
        if len(outer) == around:
            machine = Machine(steps, x, lambda request, before=requests: fails(before + request))
            events += [event[0] + str(int(event[1:]) + requests) for event in machine.trace]
            requests += machine.requests
        events += [f"F{request}" for request in reversed(outer)]
    return events, requests


UNKNOWN = "unknown"  # a link that differs between the paths that meet


class State:
    """What the generator knows: the Domain and the links of each living node."""

    def __init__(self):
        self.nodes, self.links, self.domains, self.dead, self.reached = {}, {}, set(), set(), True

    def copy(self):
        other = State()
        other.reached = self.reached
        other.nodes, other.links = dict(self.nodes), dict(self.links)
        other.domains, other.dead = set(self.domains), set(self.dead)
        return other

    def meet(self, *others):
        for other in others:
            assert self.nodes == other.nodes and self.domains == other.domains
            for key, target in other.links.items():
                if self.links[key] != target:
                    self.links[key] = UNKNOWN


class Generator:
    """A random program for a shape. With `bad`, one step breaks that rule, or `broken` stays False."""

    def __init__(self, seed, shape, count=None, bad=None, size=6):
        self.random, self.shape, self.bad, self.broken = random.Random(seed), shape, bad, False
        self.ids, self.numbers, self.size = itertools.count(), itertools.count(), size
        self.matches = 0
        self.count = count or self.random.choice((2, 2, 3, 3, 4))
        self.steps = self.nest(State(), self.count)

    def pick(self, things):
        return self.random.choice(sorted(things, key=str))

    def nest(self, state, left):
        """Steps that end all of `state`"""
        steps = self.some(state)
        if left:
            return [*steps, self.grant(state, left)]
        return steps + self.ends(state, True)

    def new(self, state, own):
        node = next(self.ids)
        domain = node if own else self.pick(state.domains)
        values = {f: self.shape.value(self.random, f) for f in self.shape.others}
        for f in self.shape.links:
            values[f] = self.random.choice((None, *state.nodes, *state.dead)) if self.random.random() < .4 else None
        state.nodes[node] = domain
        state.domains.add(domain)
        state.links |= {(node, f): values[f] for f in self.shape.links}
        return node, domain, values

    def grant(self, state, left):
        none, some = state.copy(), state.copy()
        own = not state.domains or self.random.random() < .2
        node, domain, values = self.new(some, own)
        return "grant", node, own, domain, values, self.ends(none, False), self.nest(some, left - 1)

    def ends(self, state, more):
        steps = []
        while state.nodes or state.domains:
            empty = state.domains - set(state.nodes.values())
            if empty and (not state.nodes or self.random.random() < .5):
                domain = self.pick(empty)
                state.domains.remove(domain)
                steps.append(("finalize", domain))
                continue
            if more and self.random.random() < .7:
                steps += self.some(state, 2)
            if self.chance("early") and state.nodes:
                domain = self.pick(set(state.nodes.values()))
                return [*steps, ("finalize", domain), *self.ends(state, False)]
            node = self.pick(state.nodes)
            if self.chance("leak"):
                state.nodes.pop(node)
                continue
            steps += self.release(state, node)
        return steps

    def chance(self, bad, chance=.4):
        if self.bad != bad or self.broken or self.random.random() > chance:
            return False
        self.broken = True
        return True

    def release(self, state, node):
        state.nodes.pop(node)
        state.dead.add(node)
        for key in [key for key in state.links if key[0] == node]:
            state.links.pop(key)
        return [("free", node)]

    def some(self, state, size=None, writable=None, depth=1):
        steps = []
        for _ in range(self.random.randrange(size or self.size)):
            if state.nodes:
                steps += self.step(state, writable, depth)
        return steps

    def place(self, state, hops):
        """A living node, and a way to it by links that are known to be good"""
        start = node = self.pick(state.nodes)
        way = []
        for _ in range(hops):
            good = [f for f in self.shape.links if state.links[node, f] in state.nodes]
            if not good:
                break
            field = self.pick(good)
            node = state.links[node, field]
            way.append((field, node))
        return (start, tuple(way)), node

    def wrong(self, state):
        """A step that breaks `bad`, if there is a chance now"""
        reach = [(node, field, target) for (node, field), target in sorted(state.links.items())
                 if target not in (None, UNKNOWN)]
        if self.bad == "stale" and state.dead:
            stale = [(node, ((field, None),)) for node, field, target in reach if target in state.dead]
            if stale and self.chance("stale", .8):
                return self.touch(state, self.random.choice(stale))
        if self.bad == "stale-ptr" and state.dead and self.chance("stale-ptr"):
            return self.touch(state, (self.pick(state.dead), ()))
        if self.bad == "twice" and state.dead and self.chance("twice"):
            return [("free", self.pick(state.dead))]
        if self.bad == "domain" and len(set(state.nodes.values())) > 1:
            wrong = [(node, ((field, other),)) for node, field, target in reach if target in state.nodes
                     for other in state.nodes if state.nodes[other] != state.nodes[target]]
            if wrong and self.chance("domain", .8):
                return self.touch(state, self.random.choice(wrong))
        return None

    def touch(self, state, place):
        field = self.pick(self.shape.fields)
        if self.shape.fields[field] == "link":
            if self.random.random() < .5:
                return [("link", place, field, None)]
        elif self.random.random() < .5:
            return [("set", place, field, self.shape.value(self.random, field))]
        return [("see", next(self.numbers), place, field, self.shape.fields[field] == "link")]

    def step(self, state, writable, depth):
        wrong = self.wrong(state) if state.reached else None
        if wrong:
            return wrong
        chance = self.random.random()
        place, node = self.place(state, self.random.choice((0, 0, 1, 1, 2, 3)))
        fields = [f for f in self.shape.fields if writable is None or (node, f) in writable]
        if chance < .3 or not fields:
            if not self.shape.fields:
                return []
            field = self.pick(self.shape.fields)
            return [("see", next(self.numbers), place, field, self.shape.fields[field] == "link")]
        if chance < .8:
            field = self.pick(fields)
            if self.shape.fields[field] != "link":
                return [("set", place, field, self.shape.value(self.random, field))]
            source = self.pick(state.links)
            if self.random.random() < .3:
                state.links[node, field] = state.links[source]
                return [("copy", place, field, *source)]
            target = self.pick([None, *state.nodes, *state.nodes, *list(state.dead)[:1]])
            state.links[node, field] = target
            return [("link", place, field, target)]
        if writable is None and chance < .84:
            source, node = self.pick(state.nodes), self.pick(state.nodes)
            state.links |= {(node, f): state.links[source, f] for f in self.shape.links}
            return [("whole", source, node)]
        if writable is None and chance < .92 and self.random.random() < .6:
            return self.match(state)
        if not depth or writable is not None:
            return []
        if chance < .88:
            return self.release(state, node) if len(state.nodes) > 1 else []
        if chance < .92:
            none, some = state.copy(), state
            node, domain, values = self.new(some, False)
            body = self.some(some, 4, None, 0)
            steps = "grant", node, False, domain, values, self.some(none, 3, None, 0), \
                [*body, *self.release(some, node)]
            some.dead.discard(node)  # its ptr has no name after the arm
            none.dead = some.dead
            some.meet(none)
            return [steps]
        if chance < .96:
            yes, no = state, state.copy()
            gone = self.pick(state.nodes) if self.random.random() < .3 and len(state.nodes) > 1 else None
            arms = [self.some(arm, 4, None, 0) + (self.release(arm, gone) if gone is not None else [])
                    for arm in (yes, no)]
            yes.meet(no)
            return [("if", *arms)]
        writable = {(n, f) for n in state.nodes for f in self.shape.fields if self.random.random() < .3}
        for key in writable & set(state.links):
            state.links[key] = UNKNOWN
        body = self.some(state, 5, writable, 0)
        for key in writable & set(state.links):
            state.links[key] = UNKNOWN
        return [("loop", body)]


    def match(self, state):
        """Both arms can do anything, but only the state of an arm that can run goes on."""
        if not state.links or self.matches > 8:
            return []
        self.matches += 1
        node, field = self.pick(state.links)
        target, name = state.links[node, field], next(self.ids)
        if target in state.dead:
            return []
        domain = state.nodes[target] if target in state.nodes else self.pick(state.domains)
        none, some = state.copy(), state.copy()
        none.reached = state.reached and target in (None, UNKNOWN)
        some.reached = state.reached and target is not None
        if target is None or (target == UNKNOWN and not some.reached):
            some.nodes[name] = domain
            some.links |= {(name, f): UNKNOWN for f in self.shape.links}
        arms = [self.some(none, 4, None, 0), self.some(some, 4, None, 0)]
        if target not in (None, UNKNOWN):
            arms[1] = [self.rename(step, target, name) for step in arms[1]]
        after = [arm for arm in (none, some) if arm.reached or not state.reached]
        for arm in after:
            arm.nodes.pop(name, None)
            arm.links = {key: UNKNOWN if to == name else to for key, to in arm.links.items() if key[0] != name}
        after[0].meet(*after[1:])
        state.links = after[0].links
        return [("match", (node, ()), field, name, domain, *arms)]

    def rename(self, step, old, new):
        """Use the name that the arm binds in some places."""
        return tuple((new, part[1]) if k == (2 if step[0] == "see" else 1) and isinstance(part, tuple)
                     and part[0] == old and self.random.random() < .7 else part for k, part in enumerate(step))


class Source:
    """`style` picks between ways to write the same step."""

    def __init__(self, shape, steps, style=0, unrelated="", around=()):
        self.shape, self.random, self.count = shape, random.Random(style), itertools.count()
        self.seen, self.domain = {}, {}
        for x, _, _, machine in () if style is None else runs(steps):
            for number, values in machine.seen.items():
                self.seen.setdefault(number, {}).setdefault(x, set()).update(values)
        self.domains(steps)
        body = self.block(steps)
        for type_, value in around:
            body = self.outer(type_, value, body)
        self.text = f"{unrelated}{shape.declaration()}{self.helpers()}fn f(x: u8) -> unit {{\n{body}unit }}\n" \
            f"fn main() -> unit {{ {' '.join(f'f(u8({x}));' for x in INPUTS)} unit }}\n"

    def outer(self, type_, value, body):
        n = next(self.count)
        return f"""match try_allocate_one<{type_}>() {{ None => {{ unit }}, Some(g) => {{
let OneBacking {{ allocation, raw }} = g; let o{n} = allocation; let slot{n} = into_slot<{type_}>(raw);
let life{n} = lifetime_domain(); let w{n} = loan_read(life{n}) {{ |s| initialize(slot{n}, {value}, s) }};
{body}let y{n} = loan_exclusive_read(life{n}) {{ |z| destroy(w{n}, z) }}; let z{n} = erase_slot<{type_}>(y{n});
deallocate(o{n}, z{n}); finalize_domain(life{n}); unit }}, }};
"""

    def domains(self, steps):
        for step in steps:
            if step[0] == "grant":
                self.domain[step[1]] = step[3]
            for part in step:
                if isinstance(part, list):
                    self.domains(part)

    def helpers(self):
        name, text = self.shape.name, ""
        for k, (field, kind) in enumerate(self.shape.fields.items()):
            type_ = f"Option<ptr<{name}>>" if kind == "link" else kind
            text += f"fn put{k}(n: ref<write, {name}>, v: {type_}) -> unit {{ store(n@{field}, v); unit }}\n"
            text += f"fn get{k}(n: ref<read, {name}>) -> {type_} {{ read(n@{field}) }}\n" if kind != "link" else ""
        return text

    def block(self, steps):
        return "".join(getattr(self, "do_" + step[0])(*step[1:]) for step in steps)

    def store(self, reference, field, value):
        how = self.random.randrange(4)
        if how == 0:
            return f"replace({reference}@{field}, {value}); "
        if how == 1:
            return f"put{list(self.shape.fields).index(field)}({reference}, {value}); "
        return f"store({reference}@{field}, {value}); "

    def fresh(self):
        return f"t{next(self.count)}"

    def do_grant(self, node, own, domain, values, none, some):
        start = f"let d{domain} = lifetime_domain(); " if own else ""
        fields = [f"{f}: {self.shape.text(f, value if kind != 'link' or value is None else f'p{value}')}"
                  for (f, kind), value in ((item, values[item[0]]) for item in self.shape.fields.items())]
        self.random.shuffle(fields)
        return f"match try_allocate_one<{self.shape.name}>() {{ None => {{ {self.block(none)}unit }}, " \
            f"Some(g{node}) => {{\nlet OneBacking {{ allocation, raw }} = g{node}; let a{node} = allocation; " \
            f"let s{node} = into_slot<{self.shape.name}>(raw); {start}let p{node} = loan_read(d{domain}) {{ |s| " \
            f"initialize(s{node}, {self.shape.name} {{ {', '.join(fields)} }}, s) }};\n{self.block(some)}unit }}, }};\n"

    def at(self, place, access, use):
        """`use(ref)` is a unit block that uses the node at `place`."""
        node, hops = place
        ways = [self.domain[node], *(None if by is None else self.domain[by] for _, by in hops)]
        ways = [ways[0] if way is None else way for way in ways]
        if len(set(ways)) == 1 and self.random.random() < .5:
            text, pointer = f"loan_read(d{ways[0]}) {{ |s| ", f"p{node}"
            for field, _ in hops:
                r, q = self.fresh(), self.fresh()
                text += f"let {r} = ref_from_ptr(read, {pointer}, s); match read({r}@{field}) {{ " \
                    f"None => {{ assert(false); unit }}, Some({q}) => {{ "
                pointer = q
            r = self.fresh()
            return f"{text}let {r} = ref_from_ptr({access}, {pointer}, s); {use(r)}unit{' }, }' * len(hops)} }};\n"
        text, pointer = "", f"p{node}"
        for (field, _), way in zip(hops, ways):
            link, r, q = self.fresh(), self.fresh(), self.fresh()
            text += f"let {link} = loan_read(d{way}) {{ |s| let {r} = ref_from_ptr(read, {pointer}, s); " \
                f"read({r}@{field}) }}; match {link} {{ None => {{ assert(false); unit }}, Some({q}) => {{ "
            pointer = q
        r = self.fresh()
        return f"{text}loan_read(d{ways[-1]}) {{ |s| let {r} = ref_from_ptr({access}, {pointer}, s); {use(r)}unit }}" \
            + "; unit }, }" * len(hops) + ";\n"

    def do_link(self, place, field, node):
        value = self.shape.text(field, None if node is None else f"p{node}")
        return self.at(place, "write", lambda r: self.store(r, field, value))

    def do_copy(self, place, field, node, source):
        link, r = self.fresh(), self.fresh()
        return f"let {link} = loan_read(d{self.domain[node]}) {{ |s| let {r} = ref_from_ptr(read, p{node}, s); " \
            f"read({r}@{source}) }}; " + self.at(place, "write", lambda r: self.store(r, field, link))

    def do_whole(self, source, node):
        copy = self.fresh()
        return f"let {copy} = loan_read(d{self.domain[source]}) {{ |s| let r = ref_from_ptr(read, p{source}, s); " \
            f"read(r) }}; loan_read(d{self.domain[node]}) {{ |s| let r = ref_from_ptr(write, p{node}, s); " \
            f"store(r, {copy}) }};\n"

    def do_set(self, place, field, value):
        return self.at(place, "write", lambda r: self.store(r, field, self.shape.text(field, value)))

    def do_see(self, number, place, field, is_link):
        known = [self.seen.get(number, {}).get(x, ()) for x in INPUTS]
        known = [next(iter(values)) if len(values) == 1 else None for values in known]

        def test(value, expected):
            if expected is None:
                return "unit"
            if is_link:
                return f"match {value} {{ None => {{ assert({str(expected).lower()}); unit }}, " \
                    f"Some(q) => {{ assert({str(not expected).lower()}); unit }}, }}"
            if self.shape.fields[field] == "bool":
                return f"if ({value}) {{ assert({str(bool(expected)).lower()}); unit }} " \
                    f"else {{ assert({str(not expected).lower()}); unit }}"
            return f"assert({value} == {self.shape.text(field, expected)}); unit"

        def use(r):
            value = self.fresh()
            read = f"get{list(self.shape.fields).index(field)}({r})" if not is_link and self.random.random() < .3 \
                else f"read({r}@{field})"
            if known[0] == known[1]:
                return f"let {value} = {read}; {test(value, known[0])}; "
            return f"let {value} = {read}; if (x < u8(1)) {{ {test(value, known[0])} }} " \
                f"else {{ {test(value, known[1])} }}; "

        return self.at(place, "read", use)

    def do_match(self, place, field, node, domain, none, some):
        link, r, self.domain[node] = self.fresh(), self.fresh(), domain
        root = place[0]
        return f"let {link} = loan_read(d{self.domain[root]}) {{ |s| let {r} = ref_from_ptr(read, p{root}, s); " \
            f"read({r}@{field}) }}; match {link} {{ None => {{ {self.block(none)}unit }}, " \
            f"Some(p{node}) => {{ {self.block(some)}unit }}, }};\n"

    def do_free(self, node):
        slot, memory = self.fresh(), self.fresh()
        return f"let {slot} = loan_exclusive_read(d{self.domain[node]}) {{ |z| destroy(p{node}, z) }}; " \
            f"let {memory} = erase_slot<{self.shape.name}>({slot}); deallocate(a{node}, {memory});\n"

    def do_finalize(self, domain):
        return f"finalize_domain(d{domain});\n"

    def do_if(self, yes, no):
        return f"if (x < u8(1)) {{ {self.block(yes)}unit }} else {{ {self.block(no)}unit }};\n"

    def do_loop(self, body):
        i = self.fresh()
        return f"loop ({i} = usize(0)) {{ if ({i} < usize(2)) {{ {self.block(body)}continue({i} + usize(1)); }} " \
            "else { break unit; } };\n"


def random_shape(seed):
    chooser = random.Random(f"shape-{seed}")
    links = chooser.choice((0, 1, 1, 1, 2, 2, 2, 3))
    others = [chooser.choice(BASIC)[0] for _ in range(chooser.randrange(0 if links else 1, 5))]
    order = list(range(links + len(others)))
    chooser.shuffle(order)
    names = list(NAMES)
    chooser.shuffle(names)
    return Shape(links, others, order, chooser.choice(("Node", "Entry", "T")), names)


OTHERS = "struct Plain { a: u8, b: u16 }\nstruct Chain { up: Option<ptr<Chain>>, k: u16 }\n"
AROUND = ("u8", "u8(3)"), ("usize", "usize(4)"), ("Plain", "Plain { a: u8(1), b: u16(2) }"), \
    ("Chain", "Chain { up: Option<ptr<Chain>>::None, k: u16(5) }")
