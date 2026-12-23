"""Run with python3 ci/minimum/test_matrix.py, no built compiler required."""
from itertools import product
import os
import unittest
from unittest.mock import patch

import matrix
import selection
from examples import cases
from prepare import faults
from run import select


class Candidate(unittest.TestCase):
    def test_plan(self):
        rows = matrix.inventory()
        names = [(cfg, name) for cfg, name, *_ in rows]
        self.assertEqual(len(names), len(set(names)))
        self.assertTrue(all(reason.strip() for *_, reason in rows))
        self.assertEqual({name.removeprefix("example/") for _, name in names
                          if name.startswith("example/")}, {name for name, *_ in cases()})
        self.assertEqual(len(faults()), 31)

    def test_projections(self):
        for domain, count in (("borrow", 8), ("loop", 8), ("edge", 12)):
            axes = matrix.DOMAINS[domain][2:]
            actual = set().union(*(matrix.project(domain, p)
                                   for p in product(*(a.split() for a in axes))))
            self.assertEqual(len(actual), count)
        for omit in ("heap-write-match", "weak-down-break", "i-64-add", "wrong-mode"):
            with self.subTest(omit=omit), patch.object(
                    matrix, "cases", return_value=[c for c in cases() if c[0] != omit]):
                with self.assertRaises(ValueError):
                    matrix.plan()

    def test_pr_additions(self):
        times = {"zero": 0, "cheap": 0.19, "boundary": 0.20, "large": 10,
                 "p1_test": 10, "p12.test": 1, "other_p1": 1}
        for cfg in ("GCC", "UBSan", "ASan"):
            tests = {name: (["probe"], {}) for name in times.keys() | {"new"}}
            fixed = selection.fixed(tests, cfg)
            tests.update({name: (["probe"], {}) for name in fixed})
            if cfg == "GCC":
                self.assertTrue({"p1643_receipt-failures.unit", "parser_limits.unit",
                                 "p1654_custody_rollback.unit", "p1984_callee_field_copy.integration",
                                 "p2029_post_write_octet.integration"} <= fixed)
            with patch.dict(os.environ, NEWLANG_TEST_PREFIXES='["p1"]'), patch.object(
                    selection, "measured", return_value=times | dict.fromkeys(fixed, 2)) as measured:
                self.assertEqual(selection.candidate(tests, cfg),
                                 fixed | {"zero", "cheap", "p1_test", "p12.test", "new"})
                measured.assert_called_once_with(cfg)

    def test_timing_is_per_configuration(self):
        name = "p2429_allocations_rollback_0.unit"
        self.assertIn(name, selection.measured("ASan"))
        self.assertNotIn(name, selection.measured("GCC"))
        self.assertNotIn(name, selection.measured("UBSan"))

    def test_dependency_closure(self):
        tests = {"case": (["run"], {"DEPENDS": ["prerequisite"]}),
                 "prerequisite": (["run"], {"FIXTURES_REQUIRED": ["f"]}),
                 "setup": (["run"], {"FIXTURES_SETUP": ["f"]}),
                 "cleanup": (["run"], {"FIXTURES_CLEANUP": ["f"]})}
        self.assertEqual(selection.complete(tests, {"case"}), tests.keys())
        del tests["prerequisite"]
        with self.assertRaises(KeyError):
            selection.complete(tests, {"case"})

    def test_selection(self):
        indexed = {name: (i, {"command": ["probe"]})
                   for i, (cfg, name, *_) in enumerate(matrix.inventory(), 1)
                   if cfg == "GCC" and not name.startswith(("example/", "example-suite/"))}
        indexed["current-r"] = (999, {"command": ["python", "cmake/independent-r-cohort-runner.py"]})
        archived = next(name for cfg, name, *_ in matrix.inventory() if cfg == "archive")
        indexed[archived] = (1000, {"command": ["historic"]})
        self.assertEqual(select(indexed, "GCC"), set(indexed))
        indexed["source.unit"][1]["properties"] = [{"name": "DISABLED", "value": True}]
        with self.assertRaises(ValueError):
            select(indexed, "GCC")
        del indexed["source.unit"]
        with self.assertRaises(KeyError):
            select(indexed, "GCC")


if __name__ == "__main__":
    unittest.main()
