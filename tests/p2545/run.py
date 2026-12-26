"""The memory of the linear searches never changes an answer (#2545).

usage: run.py CC SANITIZER

memory_test.c compares the answers with and without the memory. It is also built from sources in which the
memory leaves out one part of the input. The test has to find each of these."""
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent
SOURCE = HERE.parents[1] / "src"
cc, sanitizer = sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else ""

# Every form gets the same size here, so the facts can be put in one order.
SORTED = """    enum { SIZE = 50 };
    size_t from = words;
    for (const NLLinearFact *f = search->facts; f; f = f->next)
        if (!f->unequal) {
            size_t start = words;
            write_form(input, &words, search, &f->form);
            while (words < start + SIZE)
                write_word(input, &words, 0);
            for (size_t i = start; input && i > from &&
                 memcmp(input + i, input + i - SIZE, SIZE * 8) < 0; i -= SIZE)
                for (size_t j = 0; j < SIZE; ++j) {
                    const uint64_t word = input[i + j];
                    input[i + j] = input[i + j - SIZE];
                    input[i + j - SIZE] = word;
                }
        }
"""
LOOP = """    for (const NLLinearFact *f = search->facts; f; f = f->next)
        if (!f->unequal)
            write_form(input, &words, search, &f->form);
"""
FACTOR = "        write_wide(input, words, form->terms[i].factor);\n"
CONSTANT = "    write_wide(input, words, form->constant);\n"
HIGH = "    write_word(input, words, (uint64_t)(value >> 64));\n"
WRONG = {
    "the kind": ("!goal ? 0 : search->used ? 1 : 2", "0"),
    "yes or yes without a contradiction": ("search->used ? 1 : 2", "1"),
    "the goal": ("        write_form(input, &words, search, goal);\n", "        (void)goal;\n"),
    "the order of the facts": (LOOP, SORTED),
    "the last fact": (LOOP, LOOP.replace("; f; f", "; f && f->next; f")),
    "which facts are unequal": (LOOP, LOOP.replace("        if (!f->unequal)\n", "")),
    "where a form ends": ("    write_word(input, words, form->count);\n", ""),
    "the atoms": ("        write_word(input, words, atom);\n", ""),
    "the factors": (FACTOR, ""),
    "the signs of the factors": (FACTOR, FACTOR.replace("form->terms[i].factor",
                                                        "form->terms[i].factor < 0 ? -form->terms[i].factor"
                                                        " : form->terms[i].factor")),
    "the constants": (CONSTANT, ""),
    "the upper half of the numbers": (HIGH, "    (void)(value >> 64);\n"),
    "the bounds of the types": ("        write_wide(input, words, search->maximum(search->atoms, atom));\n", ""),
    "all but the place": ("        !memcmp(known->input, input, words * sizeof(*input))) {", "        true) {"),
    "that a short search stopped": ("    if (search->combinations < SHORT_COMBINATIONS)\n",
                                    "    if (early || search->combinations < SHORT_COMBINATIONS)\n"),
}
SAME = {
    "nothing": ("", ""),
    "every input has one place": ("    return hash % MEMORY_ANSWERS;\n", "    return hash % 1;\n"),
}


def outcome(name, change):
    old, new = change
    source = (SOURCE / "linear_facts.c").read_text()
    assert not old or source.count(old) == 1, name
    with tempfile.TemporaryDirectory() as made:
        made = Path(made)
        (made / "linear_facts.c").write_text(source.replace(old, new) if old else source)
        program = made / "test"
        flags = [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"] if sanitizer not in ("", "none") else []
        subprocess.run([cc, "-std=c17", "-O2", *flags, f"-I{made}", f"-I{SOURCE}", "-o", program,
                        HERE / "memory_test.c"], check=True)
        done = subprocess.run([program], capture_output=True, text=True)
    return name, done


with ThreadPoolExecutor(2) as pool:
    same = list(pool.map(outcome, SAME, SAME.values()))
    wrong = list(pool.map(outcome, WRONG, WRONG.values()))
failed = 0
for name, done in same:
    print(f"left out: {name}: exit {done.returncode}\n{done.stdout}{done.stderr}")
    failed += done.returncode != 0
for name, done in wrong:
    found = done.returncode == 1 and "FAIL" in done.stdout
    print(f"left out: {name}: {done.stdout.strip().splitlines()[-1] if found else 'NOT FOUND ' + done.stderr}")
    failed += not found
print("FAIL" if failed else "PASS")
sys.exit(failed != 0)
