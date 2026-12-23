"""Run with python3 ci/minimum/test_matrix.py, no built compiler required."""
from itertools import product
import unittest
from unittest.mock import patch

import matrix
from examples import cases
from prepare import faults
from run import select


class Candidate(unittest.TestCase):
    def test_plan(self):
        rows = matrix.inventory()
        names = [name for _, name, *_ in rows]
        self.assertEqual(len(names), len(set(names)))
        self.assertTrue(all(reason.strip() for *_, reason in rows))
        self.assertEqual({name.removeprefix("example/") for name in names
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
