"""Run an older test without the negative sources that ordinary loops accept.

Several of these tests are pinned by their own hash lists, so they stay as they
are. run.py takes the accepted sources through native execution instead."""

import json
from pathlib import Path
import runpy
import sys


family, script, *arguments = sys.argv[1:]
admitted = {Path(name).name for name in
            json.loads((Path(__file__).resolve().parent / "admitted.json").read_text())[family]}
load = json.loads


def remaining(text):
    value = load(text)
    if isinstance(value, dict):
        for key in ("cases", "negative"):
            if isinstance(value.get(key), dict):
                value[key] = {name: case for name, case in value[key].items() if name not in admitted}
            elif isinstance(value.get(key), list):
                value[key] = [name for name in value[key] if name not in admitted]
    return value


json.loads = remaining
sys.argv = [script, *arguments]
sys.path[0] = str(Path(script).parent)
runpy.run_path(script, run_name="__main__")
