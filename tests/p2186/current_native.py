"""Probe ordinary native values for the preserved coverage inputs."""

from pathlib import Path
import runpy
import shutil


POSITIVE = runpy.run_path(str(Path(__file__).resolve().parents[1] /
                             "p2177" / "run.py"))["positive"]


def observe(compiler, work, source, expected, returns=0, hosts=None, sanitizer="none"):
    if hosts is None:
        hosts = (shutil.which("gcc"), shutil.which("clang-23") or shutil.which("clang"))
    assert all(hosts), hosts
    text = source.read_text()
    for host in hosts:
        POSITIVE(work / ("current-" + Path(host).name), compiler, host, sanitizer,
                 text, 0, returns, expected)
