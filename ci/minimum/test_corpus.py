"""Small fixtures for the corpus comparator and blind draw."""
from pathlib import Path
from subprocess import CompletedProcess
from tempfile import TemporaryDirectory
from unittest import TestCase, main
from unittest.mock import patch

import blind
import corpus
import generated


class Corpus(TestCase):
    def test_streams(self):
        for status, stderr, expected in (
                (0, b"", (0, "-")),
                (3, b"error[X-1]\nnote[Y-2]", (3, "X-1")),
                (4, b"error(cli)[V1-BACKEND-UNSUPPORTED]", (4, "V1-BACKEND-UNSUPPORTED")),
                (1, b"error[P3-INTERNAL]", None), (-1, b"", None), (3, b"", None)):
            with self.subTest(status=status), patch.object(corpus.subprocess, "run") as run:
                run.return_value = CompletedProcess([], status, b"ignored C", stderr)
                if expected:
                    self.assertEqual(corpus.observe("cc", "a.nl"), expected)
                else:
                    with self.assertRaises(RuntimeError):
                        corpus.observe("cc", "a.nl")

    def test_inventory_and_transition(self):
        with TemporaryDirectory() as tmp, patch.object(corpus, "ROOT", Path(tmp)), \
                patch.object(corpus, "TABLE", Path(tmp) / "expected.tsv"):
            path = Path(tmp) / "a.nl"
            path.touch()
            row = "a.nl\t4\tV1-BACKEND-UNSUPPORTED\n"
            corpus.TABLE.write_text(row + row)
            with self.assertRaises(ValueError):
                corpus.table(corpus.TABLE)
            corpus.TABLE.write_text(row)
            with patch.object(corpus, "observe", return_value=(0, "-")), patch("sys.stderr"):
                with self.assertRaises(RuntimeError):
                    corpus.compare("cc")
            (Path(tmp) / "new.nl").touch()
            with self.assertRaises(ValueError):
                corpus.compare("cc")

    def test_generated(self):
        a, b, c = b"aa", b"bbbb", b"c"
        kept = generated.choose([("p1", b, (3, "X")), ("p1", a, (3, "X")), ("p1", b, (3, "Y")),
                                 ("p1", c, (0, "-")), ("p2", a, (3, "X"))])
        self.assertEqual({(name.split("/")[0], text) for name, text in kept.items()},
                         {("p1", a), ("p1", b)})

    def test_blind_order(self):
        changes = [(i, {"x": "output"}) for i in range(101, 150)]
        changes.extend([(200, {}), (201, {"skip": "x"})])
        order = blind.ranking(changes)
        self.assertEqual(order, blind.ranking(reversed(changes)))
        self.assertEqual({i for i, _, _ in order}, set(range(101, 150)))
        self.assertEqual(len(order), 49)


if __name__ == "__main__":
    main()
