"""Run all or one slice of a checked CTest selection."""

from collections import Counter, defaultdict
from graphlib import CycleError, TopologicalSorter
import csv
import os
from hashlib import sha256
import json
from pathlib import Path
import re
import shutil
import subprocess
import sys
from xml.etree import ElementTree

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
LANES = {"ASan": ("a1", "a2", "a3", "a4"), "UBSan": ("u1", "u2"), "Production": ("f1", "f2")}
CAPACITY = {"ASan": 3, "UBSan": 3, "Production": 4, "all": 4}
START = re.compile(r"^\s*Start\s+(\d+):[ \t]*(.*)$", re.MULTILINE)
PASS = re.compile(r"^\s*(\d+)/(\d+)\s+Test\s+#(\d+):\s+(.+?)\s+\.+\s+Passed\s+[\d.]+ sec\s*$", re.MULTILINE)


def require(condition, message):
    if not condition:
        raise SystemExit(f"CTest shard: {message}")


def inventory(ctest, evidence, selection=()):
    with evidence.open("wb") as output:
        subprocess.run([*ctest, "--show-only=json-v1", *selection], stdout=output, check=True)
    data = json.loads(evidence.read_bytes())
    require(data["kind"] == "ctestInfo" and data["version"]["major"] == 1, "unsupported CTest inventory format")
    tests = {}
    for row in data["tests"]:
        name = row["name"]
        require(name and "\n" not in name and "\r" not in name and name not in tests,
                f"invalid or duplicate registered test {name!r}")
        require(row.get("command"), f"missing executable command for {name!r}")
        props = {item["name"]: item["value"] for item in row["properties"]}
        require(len(props) == len(row["properties"]), f"duplicate CTest properties for {name!r}")
        tests[name] = (row["command"], props)
    return tests


def measured_seconds(family):
    # #2452, runs 51278794793 and 51278794706. Only costs are cached. CTest owns membership.
    with (HERE / "seconds.tsv").open(encoding="utf-8") as stream:
        return {row["test"]: float(row[family]) for row in csv.DictReader(stream, delimiter="\t") if row[family]}


def fingerprint(names):
    data = json.dumps(sorted(names), ensure_ascii=True, separators=(",", ":"))
    return sha256(data.encode("ascii")).hexdigest()


def plan(tests, family, seconds):
    lanes = LANES[family]
    neighbors = {name: set() for name in tests}
    prerequisites = {}
    constrained = defaultdict(list)
    for name, (_, props) in tests.items():
        dependencies = set(props.get("DEPENDS", []))
        require(dependencies <= tests.keys(), f"missing CTest dependency for {name!r}: {dependencies - tests.keys()}")
        prerequisites[name] = dependencies
        for dependency in dependencies:
            neighbors[name].add(dependency)
            neighbors[dependency].add(name)
        for property_name in ("FIXTURES_SETUP", "FIXTURES_REQUIRED", "FIXTURES_CLEANUP"):
            for fixture in props.get(property_name, []):
                constrained["fixture", fixture].append(name)
        for lock in props.get("RESOURCE_LOCK", []):
            constrained["lock", lock].append(name)
        if props.get("RESOURCE_GROUPS") or props.get("GENERATED_RESOURCE_SPEC_FILE"):
            constrained["resource allocation", ""].append(name)
    try:
        TopologicalSorter(prerequisites).prepare()
    except CycleError as failure:
        raise SystemExit(f"CTest shard: CTest dependency cycle: {failure.args[1]}") from failure
    for first, *others in constrained.values():
        neighbors[first].update(others)
        for name in others:
            neighbors[name].add(first)

    # Charge serial tests a whole runner. Use the same nominal capacity
    # everywhere so hardware variation cannot change shard membership.
    def cost(name):
        props = tests[name][1]
        capacity = CAPACITY[family]
        slots = capacity if props.get("RUN_SERIAL") else min(capacity, props.get("PROCESSORS", 1))
        return max(0.05, seconds.get(name, 0.2)) * slots

    groups = []
    visited = set()
    for first in sorted(tests):
        if first in visited:
            continue
        component = set()
        remaining = {first}
        while remaining:
            name = remaining.pop()
            component.add(name)
            remaining.update(neighbors[name] - component)
        visited.update(component)
        names = sorted(component)
        groups.append((sum(cost(name) for name in names), names))
    shards = {lane: set() for lane in lanes}
    load = dict.fromkeys(lanes, 0.0)
    for weight, names in sorted(groups, key=lambda row: (-row[0], row[1])):
        lane = min(lanes, key=load.get)
        shards[lane].update(names)
        load[lane] += weight
    require(all(shards.values()), "empty selection")
    require(Counter(n for group in shards.values() for n in group) == Counter(tests.keys()),
            "slices do not form an exact partition")
    return shards


def rollback_map():
    with (HERE / "rollback.tsv").open(encoding="utf-8") as stream:
        rows = list(csv.DictReader(stream, delimiter="\t"))
    mapping = {row["test"]: row for row in rows}
    require(len(mapping) == len(rows) == 26 and len({row["representative"] for row in rows}) == 8,
            "expected exactly 26 distinct rollback tests and eight representatives")
    for name, row in mapping.items():
        rep = mapping.get(row["representative"])
        require(name.endswith("_rollback.unit") and rep and rep["test"] == rep["representative"] and
                rep["mode"] == row["mode"], f"missing representative in the same probe mode: {name}")
    return mapping


def scoped_tests(tests, scope):
    if scope == "Full":
        return tests
    mapping = rollback_map()
    require(scope == "PR", "unknown scope")
    omit = set()
    for name, row in mapping.items():
        require(name in tests, f"review obsolete rollback mapping: {name}")
        command, props = tests[name]
        expected = [row["mode"], str(ROOT / "tests/p1738/source" / row["source"]), "unused"]
        require(Path(command[0]).name == "p1673_probe" and command[1:] == expected,
                f"review changed rollback invocation: {name}")
        if name != row["representative"]:
            require(not any(k.startswith("FIXTURES_") for k in props), f"rollback fixture: {name}")
            omit.add(name)
    for name, (_, props) in tests.items():
        require(not omit.intersection(props.get("DEPENDS", [])), f"dependency excluded: {name}")
    return {name: test for name, test in tests.items() if name not in omit}


def selection_args(tests, selected):
    # CTest's explicit index list keeps exact names and works with the existing CMake 3.28 floor.
    numbers = {index: name for index, name in enumerate(tests, 1) if name in selected}
    return ["-I", "0,0,0," + ",".join(map(str, numbers))], numbers


def check_outcomes(junit, log, numbers):
    suite = ElementTree.parse(junit).getroot()
    cases = suite.findall("./testcase")
    expected_count = len(numbers)
    require(suite.get("tests") == str(expected_count) and len(cases) == expected_count, "JUnit test count differs")
    require(all(suite.get(key) == "0" for key in ("failures", "disabled", "skipped")), "JUnit failed, disabled, or skipped test")
    require(Counter(case.get("name") for case in cases) == Counter(numbers.values()), "JUnit executed names differ")
    require(all(case.get("status") == "run" and not any(case.find(key) is not None for key in ("failure", "error", "skipped"))
                for case in cases), "JUnit reports a test did not pass")

    output = log.read_text(encoding="utf-8", errors="replace")
    expected = Counter((index, name.strip()) for index, name in numbers.items())
    starts = Counter((int(index), name.strip()) for index, name in START.findall(output))
    passes = PASS.findall(output)
    require(starts == expected and Counter((int(index), name.strip()) for _, _, index, name in passes) == expected,
            "CTest started/passed names differ")
    require({int(position) for position, _, _, _ in passes} == set(range(1, expected_count + 1)) and
            {int(total) for _, total, _, _ in passes} == {expected_count}, "CTest progress counts differ")

    active = set()
    workers = 0
    for line in output.splitlines():
        if match := START.fullmatch(line):
            index = int(match[1])
            require(index not in active, "duplicate active CTest index")
            active.add(index)
            workers = max(workers, len(active))
        if match := PASS.fullmatch(line):
            index = int(match[3])
            require(index in active, "CTest completion without a start")
            active.remove(index)
    require(not active, "CTest starts without a completion")
    return workers


def main(shard, workers, build, evidence):
    family = "all" if shard == "all" else next(f for f, lanes in LANES.items() if shard in lanes)
    require(1 <= workers <= CAPACITY[family], "incorrect shard or worker count")
    evidence.mkdir(parents=True, exist_ok=True)
    ctest = ["ctest", "--test-dir", str(build)]
    tests = inventory(ctest, evidence / "inventory.json")
    scope = os.environ.get("NEWLANG_TEST_SCOPE", "Full")
    target = scoped_tests(tests, scope)
    shards = {"all": set(target)} if shard == "all" else plan(target, family, measured_seconds(family))
    print(f"{scope}: {len(target)} of {len(tests)} registered tests", flush=True)
    selected = shards[shard]
    plan_record = {
        "inventory": {"count": len(tests), "sha256": fingerprint(tests)},
        "scope": scope,
        "shard": shard,
        "slices": {lane: {"count": len(names), "sha256": fingerprint(names), "names": sorted(names)}
                   for lane, names in shards.items()},
    }
    (evidence / "plan.json").write_text(json.dumps(plan_record, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    print(f"{family} inventory count={len(tests)} sha256={fingerprint(tests)}", flush=True)
    for lane, names in shards.items():
        print(f"{family} slice {lane} count={len(names)} sha256={fingerprint(names)}", flush=True)

    selection, numbers = selection_args(tests, selected)
    chosen = inventory(ctest, evidence / "selection.json", ["--no-tests=error", *selection])
    require(chosen == {name: tests[name] for name in selected}, "actual selected command, property, or name differs")

    junit = evidence / "ctest.xml"
    log = evidence / "ctest.log"
    result = subprocess.run([*ctest, "--parallel", str(workers), *selection, "--no-tests=error", "--output-on-failure",
                             "--output-junit", str(junit), "--output-log", str(log)], check=False)
    last_test = build / "Testing/Temporary/LastTest.log"
    if last_test.is_file():
        shutil.copyfile(last_test, evidence / last_test.name)
    require(result.returncode == 0, f"CTest exited {result.returncode}")
    observed = check_outcomes(junit, log, numbers)
    require(1 <= observed <= workers, "CTest observed workers outside the configured limit")
    # Only publish after CTest, JUnit and the start/pass census agree.
    if os.environ.get("GITHUB_OUTPUT"):
        with open(os.environ["GITHUB_OUTPUT"], "a", encoding="utf-8") as out:
            print("plan=" + fingerprint([(lane, sorted(names)) for lane, names in shards.items()]), file=out)
            print("lane=" + shard, file=out)
    print(f"{family} {shard} passed={len(selected)} skipped=0 configured_workers={workers} observed_workers={observed}", flush=True)


if __name__ == "__main__":
    require(len(sys.argv) == 5, "usage: run.py SHARD WORKERS BUILD_DIR EVIDENCE_DIR")
    main(sys.argv[1], int(sys.argv[2]), Path(sys.argv[3]).resolve(), Path(sys.argv[4]).resolve())
