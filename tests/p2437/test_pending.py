"""Only an exact, known diagnostic may keep a valid program pending."""
from pathlib import Path
from subprocess import CompletedProcess
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import Mock, patch

import run


class Pending(unittest.TestCase):
    def test_pending(self):
        sources = TemporaryDirectory()
        self.addCleanup(sources.cleanup)
        path = Path(sources.name) / "carried-live-pointer.nl"
        path.write_text("fn main() -> unit {\n" + " " * 20 + "loan_read_ptr(other) { |r| read(r) }\n")
        reason = run.PENDING[path.stem]
        diagnostic = f"{path}:2:35-2:40: error(precision){reason}\n".encode()
        for code, out, err in ((3, b"", diagnostic), (0, b"", b""), (-11, b"", diagnostic),
                               (3, b"C", diagnostic), (3, b"", diagnostic + b"another diagnostic\n"),
                               (3, b"", diagnostic.replace(b"UNKNOWN", b"NESTED"))):
            invoke = Mock(return_value=CompletedProcess([], code, out, err))
            with TemporaryDirectory() as directory, patch.dict(run.SUPPORT, run=invoke):
                args = "compiler", path, Path(directory), reason, "PENDING"
                if (code, out, err) == (3, b"", diagnostic):
                    run.unavailable(*args)
                    self.assertEqual(invoke.call_count, 4)
                else:
                    with self.assertRaises(AssertionError):
                        run.unavailable(*args)


if __name__ == "__main__":
    unittest.main()
