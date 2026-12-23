"""Checks for record.py and inherit.py. Run directly; needs no network and no build."""

from copy import deepcopy
from pathlib import Path
import sys
import unittest

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import inherit
import record

FRONTEND = "Production CHECK + C17/native reference (NO LLVM; PARTIAL)"
NAMES = ["GCC", "GCC Release", "Clang", FRONTEND, *sorted(inherit.GATES)]
PIN = "actions/checkout@" + "a" * 40


def facts():
    same = {"image_version": "1", "version:gcc": "gcc 14", "packages_sha256": "p"}
    main = {"sha": "m", "tree": "t", "required": NAMES, "environments": {name: dict(same) for name in inherit.checks(NAMES)},
            "workflows": {"unreviewed_conditions": [], "unpinned_actions": [], "pins": [PIN]}}
    jobs = {}
    for name in inherit.checks(NAMES):
        shard = name in inherit.SHARDS
        members = inherit.GROUPS.get(name.split()[0], ()) if shard else (name,)
        coverage = "".join(str(int(i % len(members) == members.index(name))) for i in range(9))
        count = coverage.count("1")
        jobs[name] = {
            "conclusion": "success", "steps": [["Build", "success"], [next(iter(inherit.SKIPPED)), "skipped"]],
            "actions": [(PIN, "a" * 40)], "environment": {"commit": "c", "tree": "t", "same": dict(same)},
            "results": {"scope": "Full", "coverage": coverage, "registered": 9, "registered_sha256": "all", "executed": count, "passed": count,
                        "executed_sha256": "part" if shard else "all"},
        }
    return main, {"number": 1, "head": "h", "head_tree": "t", "jobs": jobs}


class Decide(unittest.TestCase):
    def check(self, verdict, change):
        main, pull = deepcopy(facts())
        result = change(main, pull)
        actual, differences, missing = inherit.decide(main, None if result == "no pull" else pull)
        self.assertEqual(actual, verdict, (differences, missing))
        self.assertEqual(bool(differences or missing), verdict != inherit.YES)

    def test_everything_equal(self):
        self.check(inherit.YES, lambda main, pull: None)

    def test_differences(self):
        def job(name, path, value):
            def change(main, pull):
                place = pull["jobs"][name]
                for key in path[:-1]:
                    place = place[key]
                place[path[-1]] = value
            return change
        for change in (
            lambda main, pull: main.update(tree="other"),
            lambda main, pull: pull.update(head_tree="other"),
            lambda main, pull: pull["jobs"].pop("GCC") and None,
            lambda main, pull: main["environments"]["GCC"].update({"version:gcc": "gcc 15"}),
            job("GCC", ["conclusion"], "failure"),
            job("GCC", ["conclusion"], "cancelled"),
            job("GCC", ["steps"], [["Build", "skipped"]]),
            job("GCC", ["environment", "tree"], "other"),
            job("UBSan u1", ["environment", "same", "image_version"], "2"),
            job("GCC", ["actions"], [(PIN, "b" * 40)]),
            job("GCC", ["actions"], [("actions/other@" + "a" * 40, "a" * 40)]),
            job("GCC", ["results", "passed"], 8),
            job("GCC", ["results", "executed_sha256"], "fewer"),
            job("GCC", ["results"], {"registered": 9, "registered_sha256": "", "executed": 0, "passed": 0,
                                     "executed_sha256": ""}),
            job("ASan Heavy", ["conclusion"], "skipped"),
            job("ASan a1", ["results", "registered"], 10),
            job("UBSan u1", ["results", "coverage"], "010101011"),
            job(FRONTEND, ["conclusion"], "skipped"),
            job("Production f1", ["results", "coverage"], "010101011"),
            job("Production f2", ["results", "scope"], "PR"),
            job("ASan a1", ["results", "scope"], "PR"),
            job("GCC", ["results", "scope"], "PR"),
            lambda main, pull: pull["jobs"].pop("Production f2") and None,
            lambda main, pull: pull["jobs"].pop("UBSan u2") and None,
        ):
            with self.subTest():
                self.check(inherit.NO, change)

    def test_a_missing_fact_is_not_equality(self):
        for change in (
            lambda main, pull: "no pull",
            lambda main, pull: main.update(tree=None),
            lambda main, pull: main.update(required=None),
            lambda main, pull: main.update(workflows=None),
            lambda main, pull: main["environments"].pop("GCC") and None,
            lambda main, pull: main["workflows"].update(unreviewed_conditions=["if: new"]),
            lambda main, pull: main["workflows"].update(unpinned_actions=["actions/new@v1"]),
            lambda main, pull: pull.update(head_tree=None),
            lambda main, pull: pull["jobs"]["GCC"].update(environment=None),
            lambda main, pull: pull["jobs"]["GCC"].update(results=None),
            lambda main, pull: pull["jobs"]["Clang"]["results"].pop("scope") and None,
            lambda main, pull: pull["jobs"]["ASan a2"]["results"].pop("coverage") and None,
            lambda main, pull: pull["jobs"]["GCC"].update(actions=[]),
            lambda main, pull: pull["jobs"]["GCC"]["environment"]["same"].pop("version:gcc") and None,
            lambda main, pull: (pull["jobs"]["GCC"]["environment"]["same"].update({"version:gcc": None}),
                                main["environments"]["GCC"].update({"version:gcc": None})) and None,
        ):
            with self.subTest():
                self.check(inherit.UNKNOWN, change)


class Workflows(unittest.TestCase):
    def texts(self, *names):
        return [(inherit.ROOT / ".github/workflows" / name).read_text(encoding="utf-8") for name in names]

    def test_required_workflows_are_reviewed_and_pinned(self):
        found = inherit.workflow_facts(self.texts(*inherit.WORKFLOWS))
        self.assertEqual((found["unreviewed_conditions"], found["unpinned_actions"]), ([], []))
        self.assertTrue(found["pins"])

    def test_new_condition_and_moving_action_are_reported(self):
        found = inherit.workflow_facts(["- if: github.event_name == 'push'\n  uses: actions/checkout@v4\n"
                                        "- run: echo $GITHUB_REF\n# if: a comment\n"])
        self.assertEqual(len(found["unreviewed_conditions"]), 2)
        self.assertEqual(found["unpinned_actions"], ["actions/checkout@v4"])

    def test_judge_repeats_the_required_setup(self):
        required, trial = self.texts("compiler-ci.yml", "ci-inheritance.yml")
        start, end = "      - name: Host prerequisites", "      - name: Record "
        first = required.index(start)
        setup = required[first:required.index(end, first)]
        self.assertIn(setup, trial)


class Records(unittest.TestCase):
    LOG = ("1/3 Test: a.unit\nOutput:\nTest time =   9.00 sec\n<end of output>\nTest time =   1.50 sec\n----\nTest Passed.\n"
           "2/3 Test: b.unit\nOutput:\nTest Passed.\n<end of output>\nTest time =   7.00 sec\n----\nTest Failed.\n"
           "3/4 Test: c.unit\nTest time =   0.10 sec\n----\nTest Pass Reason:\nRequired regular expression found.\n"
           "4/4 Test: d.unit\nOutput:\nstopped")

    def test_ctest_log(self):
        self.assertEqual(record.executed(self.LOG), {"a.unit": [1.5, True], "b.unit": [7.0, False], "c.unit": [0.1, True]})

    def test_report(self):
        result = {"job": "GCC", "minutes": 10, "limit_minutes": 60, "executed": 2}
        summary, notice = record.report(result, [(0.5, 5, 10, "a")])
        self.assertTrue(notice.startswith("::notice "))
        self.assertIn("| `a` | 5 | 10 | 50% |", summary)
        self.assertIn("closest b at 70%", record.report(result, [(0.7, 7, 10, "b")])[1])
        self.assertTrue(record.report(result | {"minutes": 50}, [])[1].startswith("::warning "))

    def test_marker(self):
        log = "2026 echo CI-EVIDENCE-RESULTS\n2026 CI-EVIDENCE-RESULTS {\"job\": 1}\n"
        self.assertEqual(inherit.marked(log, record.RESULTS), {"job": 1})
        self.assertIsNone(inherit.marked(log, record.ENVIRONMENT))
        self.assertIsNone(inherit.marked("CI-EVIDENCE-RESULTS {cut", record.RESULTS))


if __name__ == "__main__":
    unittest.main()
