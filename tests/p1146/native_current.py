"""Keep the frozen driver and observe the shared ordinary write in current C."""

import hashlib
from pathlib import Path
import runpy


original = Path(__file__).with_name("run.py")
tests = original.resolve().parents[1]
record = runpy.run_path(str(tests / "support/c17_native_observation.py"))["observe_record_writes"]
native = runpy.run_path(str(tests / "p2177/run.py"))["native"]
raw = original.read_bytes()
assert hashlib.sha256(raw).hexdigest() == (
    "95f6fba0ff60d6a78b8125cfa24ca5b2d005eb5bcf8a9214c91e74038c2d201f")


def observe_write(output, historical, hosts, sanitizer, folder):
    print("C226 historical/current C SHA-256", hashlib.sha256(historical).hexdigest(),
          hashlib.sha256(output).hexdigest(), flush=True)
    observed = record(output, (72, 203), ((0, 119),))
    for index, host in enumerate(dict.fromkeys(hosts)):
        case = folder / f"ordinary-write-{index}"
        case.mkdir()
        native(case, host, sanitizer, output, "plain")
        native(case, host, sanitizer, observed, "observed")


before = '        assert result.stdout == baseline, "old control generated C changed"\n'
after = ('        if name == "81-literal-write-control":\n'
         '            observe_write(result.stdout, baseline, (gcc, clang), sanitizer, raw)\n'
         '        else:\n'
         + before.replace("        ", "            ", 1))
text = raw.decode()
assert text.count(before) == 1
exec(compile(text.replace(before, after), str(original), "exec"),
     dict(globals(), __file__=str(original)))
