"""One function with many choices is checked, and its C does what the source says (#2567).

usage: branches.py NEWLANGC CC

One body once had room for 64 arms, and for 64 ways out. Now only its operations count."""
import subprocess
import sys
import tempfile
from pathlib import Path

newlangc, compiler = sys.argv[1:3]
COUNT = 70
VALUES = 0, 1, 2, 5, 63, 64, 65, 69, 70, 71, 777


def many(text):
    return "\n".join(text.replace("#", str(i)) for i in range(COUNT))


def chosen(a):
    for i in range(COUNT):
        a = a - 1 if a > i else a
    return a


# The body of each function, and its answer.
BODIES = {
    "choose": ("let c0 = a; " + "\n".join(f"let c{i + 1} = if (c{i} > u32({i})) {{ c{i} - u32(1) }} else {{ c{i} }};"
                                          for i in range(COUNT)) + f" c{COUNT}", chosen),
    "leave": (many("if (a == u32(#)) { return u32(#) + u32(7); } else { unit };") + " a",
              lambda a: a + 7 if a < COUNT else a),
    "go_on": ("loop (i = u32(0), t = u32(0)) {\nif (t > u32(1000)) { break t; } else { unit };\n"
              + many("if (i == u32(#)) { continue(i + u32(1), if (a > u32(#)) { t + u32(1) } else { t }); } "
                     "else { unit };")
              + "\nbreak t; }", lambda a: min(a, COUNT)),
    "stop": ("loop (i = u32(0)) {\n" + many("if (a == u32(#)) { break u32(#) * u32(2); } else { unit };")
             + "\nif (i < u32(3)) { continue(i + u32(1)); } else { break i; } }", lambda a: 2 * a if a < COUNT else 3),
}

with tempfile.TemporaryDirectory() as directory:
    work = Path(directory)
    (work / "many.nl").write_text("".join(f"export(c) fn {name}(a: u32) -> u32 {{\n{text}\n}}\n"
                                          for name, (text, _) in BODIES.items()))
    subprocess.run([newlangc, "--emit-c-library", work / "many", work / "many.nl"], check=True)
    calls = "".join(f'    printf("%u\\n", (unsigned){name}({value}));\n' for name in BODIES for value in VALUES)
    (work / "run.c").write_text(f'#include "many.h"\n#include <stdio.h>\nint main(void) {{\n{calls}    return 0;\n}}\n')
    subprocess.run([compiler, "-std=c17", "-O1", "-Wall", "-Wextra", "-Werror", "-o", work / "run", work / "run.c",
                    work / "many.c"], check=True)
    found = subprocess.run([work / "run"], check=True, capture_output=True, text=True).stdout.split()
expected = [str(answer(value)) for _, answer in BODIES.values() for value in VALUES]
assert found == expected, (found, expected)
print(f"{len(BODIES)} functions with {COUNT} choices")
