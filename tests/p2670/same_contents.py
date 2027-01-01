#!/usr/bin/env python3
"""What an iteration may take over from before its loop (#2670).

    python3 same_contents.py NEWLANGC CC

The loops shift values through a chain of places, one place in each iteration.
The first places get back what they already hold, until the last value arrives.
The check must refuse the use if that value is wrong, however long the chain
is. With the right value the program is accepted, and its C runs."""

import concurrent.futures
import itertools
import pathlib
import subprocess
import sys
import tempfile

DELAYS = (1, 2, 3, 5, 8)
LONG = 40
# name: declaration, before the loop, the value of each place, the one that
# arrives last in a wrong program, and the use of the first place, X.
FACTS = {
    "number": ("", "", "p", "q", "p - X"),
    "bool": ("", "let g = p <= q; let n = q < p;", "g", "n",
             "if (X) { q - p } else { p - q }"),
    "order": ("struct R { lo: u8, hi: u8 }\n", "", "R { lo: p, hi: q }",
              "R { lo: q, hi: p }", "X@hi - X@lo"),
}


def loop(count, times, body):
    return (f"loop ({count} = u8(0)) {{ if ({count} >= u8({times})) "
            "{ break unit; } else { unit }; "
            f"{body} continue({count} + u8(1)); }};")


def program(fact, place, delay, wrong):
    declare, before, right, last, use = FACTS[fact]
    values = [right] * delay + [last if wrong else right]
    start = " ".join(f"let x{i} = {v};" for i, v in enumerate(values))
    shift = " ".join(f"let t{i} = x{i + 1}; "
                     f"loan_write(x{i}) {{ |w| store(w, t{i}) }};"
                     for i in range(delay))
    use = f"let u = {use.replace('X', 'x0')};"
    body = {
        "inside": loop("i", 50, f"{use} {shift}"),
        "after": f"{loop('i', 50, shift)} {use}",
        "outer": loop("j", 50, f"{use} {loop('i', 1, shift)}"),
        "inner": loop("j", 2, loop("i", 50, f"{use} {shift}")),
    }[place]
    return (f"{declare}fn go(p: u8, q: u8) -> unit {{\n"
            "    if (p <= q) { unit } else { return unit; };\n"
            f"    {before} {start}\n    {body}\n    unit\n}}\n"
            "fn main() -> unit { go(u8(3), u8(7)); go(u8(4), u8(4)); unit }\n")


def answer(job):
    compiler, cc, folder, fact, place, delay, wrong = job
    name = f"{fact}-{place}-{delay}-{'wrong' if wrong else 'right'}"
    path = folder / (name + ".nl")
    path.write_text(program(fact, place, delay, wrong))
    check = subprocess.run([compiler, "--check", str(path)],
                           capture_output=True, text=True)
    made = subprocess.run([compiler, str(path)], capture_output=True, text=True)
    if wrong:
        code = "[INTEGER-ARITHMETIC-PRECISION]"
        good = check.returncode == made.returncode == 3 and \
            code in check.stderr and code in made.stderr
        return None if good else f"{name}: not refused: {check.stderr[:300]}"
    if check.returncode or made.returncode:
        return f"{name}: refused: {(check.stderr + made.stderr)[:300]}"
    if delay not in (2, LONG):
        return None
    c17, out = path.with_suffix(".c"), path.with_suffix(".out")
    c17.write_text(made.stdout)
    for command in ([cc, "-std=c17", "-fsanitize=address,undefined",
                     "-fno-sanitize-recover=all", str(c17), "-o", str(out)],
                    [str(out)]):
        ran = subprocess.run(command, capture_output=True, text=True)
        if ran.returncode:
            return f"{name}: does not run: {ran.stderr[:300]}"
    return None


def main():
    compiler, cc = sys.argv[1:3]
    with tempfile.TemporaryDirectory() as folder:
        uses = itertools.chain(
            itertools.product(FACTS, ("inside", "after", "outer", "inner"),
                              DELAYS, (False, True)),
            itertools.product(("number",), ("inside",), (LONG,),
                              (False, True)))
        jobs = [(compiler, cc, pathlib.Path(folder), *use) for use in uses]
        with concurrent.futures.ThreadPoolExecutor(4) as pool:
            faults = [fault for fault in pool.map(answer, jobs) if fault]
    for fault in faults:
        print(fault, file=sys.stderr)
    print(f"{len(jobs) - len(faults)} of {len(jobs)} as written")
    return bool(faults)


if __name__ == "__main__":
    sys.exit(main())
