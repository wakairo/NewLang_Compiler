"""A search that looks at less never proves more, and each check of a proof counts (#2545, #2554, #2567, #2590).

usage: run.py CC SANITIZER

answers_test.c compares the answers with all values of small questions, and with what is known of large ones. It is
also built from sources that leave out one check, or take a limit for an answer. The test has to find each of these."""
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent
SOURCE = HERE.parents[1] / "src"
cc, sanitizer = sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else ""

WRONG = {
    "that a search reached its limit": ("    return search->cut ? NL_LINEAR_LIMIT : NL_LINEAR_NO;\n",
                                        "    return NL_LINEAR_NO;\n"),
    "that the facts of a proof were not all compared": ("!contradicts(&used) && !used.cut", "!contradicts(&used)"),
    "one combination of the limit": ("search->combinations == search->limit", "search->combinations + 1 >= search->limit"),
    "that a proof would need more facts": ("        search->cut |= goal->count > 0;\n", ""),
    "that a sum has too many terms": ("""!add_product(&rest->constant, 1 - times, 1))) {
        *cut = true;
""", """!add_product(&rest->constant, 1 - times, 1))) {
"""),
    "one of the facts": ("depth <= MAX_COMBINED_FACTS", "depth < MAX_COMBINED_FACTS"),
    "the bounds of the types in an example": ("example->values[i].value < 0 ||", "search->facts == NULL ||"),
    "the goal in an example": ("return !wrong || (example_sum(example, wrong, &sum) && sum <= 0)", "return true"),
    "the values that an example lacks": ("if (v == example->count ||", "if (v == example->count) continue; if ("),
    "a last look at an example": ("return example_holds(&example, search, goal ? &wrong : NULL)", "return true"),
    "the unequal facts in an example": ("(f->unequal ? !sum : sum > 0)", "(!f->unequal && sum > 0)"),
    "the exact decision": ("exact = decide(search, goal)", "exact = NL_LINEAR_LIMIT"),
    "whether the facts of a decision agree": ("if (decide(&agree, NULL) != NL_LINEAR_NO)", "if (false)"),
    "the facts of a decision": ("        if (holds && !wrong && used)\n", "        if (false)\n"),
    "the signs in a proof": ("        holds = factor >= 0;\n", ""),
    "the atoms in a proof": ("        holds = !sum[i];\n", "        holds = true;\n"),
    "the sum of a proof": ("    holds = holds && sum[t->atom_count] < 0;\n", ""),
    "that a proof takes one from the goal": ("        if (holds && wrong)\n", "        if (false)\n"),
    "the bounds of the types in a decision": ("                search->how.maximum(search->how.atoms, t->atoms[i]));\n", "                1);\n"),
    "the facts under the values of a decision": ("(i < t->fact_count ? sum <= 0 : sum > 0)", "(i < t->fact_count || sum > 0)"),
    "what is not a whole number": ("            sign * form->terms[i].factor;\n", "            sign * (form->terms[i].factor > 0 ? 1 : -1);\n"),
    "the goal under earlier values": ("(!kept_sum(values, count, goal, &sum) || sum <= 0)", "false"),
    "the facts under earlier values": ("(kept_sum(values, count, &f->form, &sum) && sum <= 0)", "true"),
    "which atom an earlier value is of": ("            values[t->atoms[t->row_names[r]]] =\n", "            values[t->row_names[r]] =\n"),
    "the stronger one of two facts": ("else if (all[i].form.constant < f->form.constant)", "else if (false)"),
    "that two facts have other terms": ("!same_terms(&all[i].form, &f->form)", "false"),
}
SAME = {"nothing": ("", "")}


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
                        HERE / "answers_test.c"], check=True)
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
