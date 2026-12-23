"""Run directly. Exercises the actual gate scripts without a GitHub runner."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

import run
import scope


class Shards(unittest.TestCase):
    def test_partition(self):
        tests = {str(i): ([], {}) for i in range(20)}
        tests["0"][1]["DEPENDS"] = ["1"]
        tests["1"][1]["FIXTURES_REQUIRED"] = ["db"]
        tests["2"][1]["FIXTURES_SETUP"] = ["db"]
        tests["2"][1]["RESOURCE_LOCK"] = ["disk"]
        tests["3"][1]["RESOURCE_LOCK"] = ["disk"]
        for family in run.LANES:
            plan = run.plan(tests, family, {})
            self.assertEqual(plan, run.plan(dict(reversed(tests.items())), family, {}))
            self.assertTrue(any({"0", "1", "2", "3"} <= group for group in plan.values()))
            self.assertCountEqual([name for group in plan.values() for name in group], tests.keys())
        tests["1"][1]["DEPENDS"] = ["0"]
        with self.assertRaises(SystemExit):
            run.plan(tests, "ASan", {})
        tests["1"][1]["DEPENDS"] = ["not registered"]
        with self.assertRaises(SystemExit):
            run.plan(tests, "ASan", {})

    def test_real_ctest(self):
        with tempfile.TemporaryDirectory() as name:
            directory = Path(name)
            (directory / "CTestTestfile.cmake").write_text("".join(
                f'add_test(t{i} "{sys.executable}" "-c" "print({i})")\n' for i in range(12)))
            for family, lanes in run.LANES.items():
                plans = set()
                for lane in lanes:
                    out = directory / (lane + ".out")
                    with patch.dict(os.environ, GITHUB_OUTPUT=str(out), NEWLANG_TEST_SCOPE="Full"):
                        run.main(lane, 2, directory, directory / lane)
                    plan, actual = out.read_text().splitlines()
                    self.assertEqual(actual, "lane=" + lane)
                    plans.add(plan)
                self.assertEqual(len(plans), 1)

    def test_pr_diff(self):
        event = {"pull_request": {"base": {"sha": "base"}, "head": {"sha": "head"}, "labels": []}}
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "event.json"
            path.write_text(json.dumps(event))
            with patch.dict(os.environ, GITHUB_EVENT_NAME="pull_request", GITHUB_EVENT_PATH=str(path)):
                for parents, diff, expected in (
                    (b"base head", b"docs/a.md\0", "PR"),
                    (b"base head", b"src/semantic_check.c\0CMakeLists.txt\0tests/new/check.c\0", "PR"),
                    (b"base head", b"src/semantic_check.c\0docs/a.md\0", "PR"),
                    (b"base head", b"src/semantic_check.c\0.github/deleted\0", "Full"),
                    (b"base head", b"", "Full"),
                    (b"base head", b"src/truncated", "Full"),
                    (b"base head", b"src/\xff\0", "Full"),
                    (b"old head", b"docs/a.md\0", "Full"),
                ):
                    with patch.object(subprocess, "check_output", side_effect=[parents, diff]):
                        self.assertEqual(scope.choose(), expected)
                with patch.object(subprocess, "check_output", side_effect=OSError("missing")):
                    self.assertEqual(scope.choose(), "Full")
                event["pull_request"]["labels"].append({"name": "ci-full"})
                path.write_text(json.dumps(event))
                with patch.object(subprocess, "check_output", side_effect=[b"base head", b"src/new.c\0"]):
                    self.assertEqual(scope.choose(), "Full")

    def test_scope(self):
        for event in ("push", "workflow_dispatch", "unknown"):
            with patch.dict(os.environ, GITHUB_EVENT_NAME=event):
                self.assertEqual(scope.choose(), "Full")
        for path in ("CMakeLists.txt", "tests/new/CMakeLists.txt", "cmake/ctest-timeout-budgets.cmake",
                     "tests/a.cmake", "src/semantic_check.c", "tests/p2437/run.py", "README.md", "tests/p1738/source/new.nl"):
            self.assertEqual(scope.classify([path]), "PR")
        tests = {"new.unit": (["probe"], {})}
        mapping = run.rollback_map()
        self.assertEqual(len(mapping), 26)
        sources = set()
        for name, row in mapping.items():
            source = "tests/p1738/source/" + row["source"]
            sources.add(source)
            tests[name] = (["p1673_probe", row["mode"], str(run.ROOT / source), "unused"], {})
        self.assertEqual(len(sources), 26)
        for path in (*sources, ".github/ctest-shards/run.py", ".github/workflows/compiler-ci.yml",
                     "tests/p1673/probe.c", "tests/p1673/receipt_mutation.c",
                     "tests/p1738/CMakeLists.txt"):
            self.assertEqual(scope.classify(["src/semantic_check.c", path]), "Full", path)
        self.assertEqual(scope.classify([]), "Full")
        self.assertEqual(run.scoped_tests(tests, "Full"), tests)
        scope_name = scope.classify(["src/semantic_check.c", "CMakeLists.txt", "tests/new/check.c"])
        selected = run.scoped_tests(tests, scope_name)
        representatives = {row["representative"] for row in mapping.values()}
        self.assertEqual(len(representatives), 8)
        self.assertEqual(selected.keys(), representatives | {"new.unit"})
        with self.assertRaises(SystemExit):
            run.scoped_tests(tests, "unknown")
        excluded = next(iter(tests.keys() - selected.keys()))
        command = tests[excluded][0]
        with self.assertRaises(SystemExit):
            run.scoped_tests(tests | {excluded: (command[:-1], {})}, "PR")
        tests["new.unit"][1]["DEPENDS"] = [excluded]
        with self.assertRaises(SystemExit):
            run.scoped_tests(tests, "PR")
        tests.pop(excluded)
        with self.assertRaises(SystemExit):
            run.scoped_tests(tests, "PR")

    def test_gates(self):
        import yaml
        for family, lanes in run.LANES.items():
            file = "compiler-frontend-ci.yml" if family == "Production" else "compiler-ci.yml"
            jobs = yaml.safe_load((run.ROOT / ".github/workflows" / file).read_text())["jobs"]
            gate = jobs[family.lower()]
            if family == "Production":
                self.assertEqual(gate["name"], "Production CHECK + C17/native reference (NO LLVM; PARTIAL)")
            self.assertEqual(gate["if"], "${{ always() }}")
            self.assertEqual(set(gate["needs"]), set(lanes))
            self.assertEqual(set(gate["env"]["EXPECTED"].split()), set(lanes))
            for lane in lanes:
                self.assertEqual(set(jobs[lane]["outputs"]), {"plan", "lane"})
                self.assertEqual(jobs[lane]["env"]["LANE"], lane)
                self.assertEqual(jobs[lane]["name"], f"{family} {lane}")
            def status(rows):
                return subprocess.run([sys.executable, "-c", gate["steps"][0]["run"]],
                                      env=dict(os.environ, EXPECTED=" ".join(lanes), RESULTS=json.dumps(rows)),
                                      capture_output=True).returncode
            good = {k: {"result": "success", "outputs": {"lane": k, "plan": "a"*64}} for k in lanes}
            self.assertEqual(status(good), 0)
            for lane in lanes:
                self.assertNotEqual(status({k: v for k, v in good.items() if k != lane}), 0)
                for result in ("skipped", "cancelled", "failure"):
                    self.assertNotEqual(status(good | {lane: good[lane] | {"result": result}}), 0)
            for outputs in ({}, {"lane": lanes[0], "plan": "b"*64}):
                self.assertNotEqual(status(good | {lanes[0]: {"result": "success", "outputs": outputs}}), 0)


if __name__ == "__main__":
    unittest.main()
