"""Unit tests for CI timing reports."""
import unittest

import record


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


if __name__ == "__main__":
    unittest.main()
