"""Check the file-driven connected-building run, not just a native test fixture."""
import json
import math
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

CLI, EXAMPLES = map(Path, sys.argv[1:])
A = [(4, 10, 2), (9, 20, 2)]
B = [(9, 10, 2), (14, 20, 2)]
TRIM = [(4, 11, 1), (9, 21, 1)]


def call(path, threads=1, cache=False):
    args = [CLI, path, "--threads", str(threads)]
    if cache:
        args.append("--support-cache")
    return subprocess.run(args, capture_output=True, check=False)


def trace(path, threads=1, cache=False):
    run = call(path, threads, cache)
    assert run.returncode == 0 and not run.stderr, run.stderr.decode(errors="replace")
    return run.stdout


def mask(body):
    cells = {(x, y, z): packed for x, y, z, packed in body["voxels"]}
    assert len(cells) == len(body["voxels"]) == body["cells"]
    return cells


def verify(path, hit):
    raw = trace(path)
    assert trace(path, 4) == raw
    if hit:
        assert trace(path, 4, True) == raw
    header, initial, *events, end = map(json.loads, raw.splitlines())
    assert header["scene"] == "toy-building-v1" and header["gravity"] == [0, -9.81, 0]
    assert header["fixed_dt_s"] == 1/60 and header["end_tick"] == 540
    fixed = mask(initial["source"])
    assert initial["tick"] == 0 and len(fixed) == 900
    state = initial["state_hash"]
    changes = {30: 0, 210: 1}
    edits = [r for r in events if r["event"] == "cut"]
    assert [r["source_tick"] for r in edits] == list(changes)
    rows = [r for r in events if r["event"] == "step"]
    assert len(rows) == 540 and len(events) == 542
    for t, row in enumerate(rows):
        assert row["source_tick"] == t and row["tick"] == t+1
        level = changes.get(t)
        if level is not None:
            cut = edits[level]
            cell = (A if hit else TRIM)[level]
            assert cut["kind"] == "authored" and tuple(cut["cell"]) == cell and not cut["released"]
            assert cut["before_hash"] == state != cut["after_hash"]
            assert cut["before_source_cells"] == len(fixed) == cut["after_source_cells"] + 1
            state = cut["after_hash"]
            del fixed[cell]
        assert row["before_hash"] == state
        state = row["state_hash"]
        loads = {tuple(l["cell"]): abs(l["signed_load"]) for l in row["graph"]["links"]}
        expected = {}
        for tick, i in changes.items():
            if not hit or t < tick:
                expected[A[i]], expected[B[i]] = 5886, 11772
            elif t == tick:
                expected[B[i]] = 17658
        assert loads == expected and row["graph"]["rooted_reaction"] == sum(expected.values())
        if hit and level is not None:
            assert tuple(row["automatic_cut"]) == B[level] and row["released"] == [2 + level]
            del fixed[B[level]]
            child = row["dynamic"][-1]
            assert child["grid_dimensions"] == [8, 2, 6] and child["cells"] == 96
            for (x, y, z), packed in mask(child).items():
                origin = (3, 10, 3) if level == 0 else (8, 20, 3)
                assert fixed.pop((origin[0]+x, origin[1]+y, origin[2]+z)) == packed
        else:
            assert row["automatic_cut"] is None and not row["released"]
        if level is not None:
            assert mask(row["source"]) == fixed
        assert row["source"]["cells"] == len(fixed)
        assert math.dist(row["source"]["grid_position"], [0]*3) < 1e-12
        count = sum(t >= edit for edit in changes) if hit else 0
        assert [b["id"] for b in row["dynamic"]] == list(range(2, 2+count))
        assert 0 <= row["max_penetration"] < .025
        if count < 2:
            assert not row["dynamic_contact_pairs"] and not row["dynamic_impulse_pairs"] and not row["contact_wake_events"]
    assert end == {"event": "end", "tick": 540, "state_hash": state, "reset_verified": True}
    return rows


hit = verify(EXAMPLES / "toy-building.voxreplay", True)
trim = verify(EXAMPLES / "toy-building-trim.voxreplay", False)
assert hit[:30] == trim[:30]
assert hit[-1]["source"]["cells"] == 704 and trim[-1]["source"]["cells"] == 898
impact = next(i for i, row in enumerate(hit) if row["dynamic_impulse_pairs"])
assert impact > 210 and hit[impact]["contact_wake_events"] == 1
old = hit[209]["dynamic"][0]
assert old["sleeping"] and all(row["dynamic"][0] == old for row in hit[150:impact])
assert not hit[impact]["dynamic"][0]["sleeping"] and math.hypot(*hit[impact]["dynamic"][0]["velocity"]) > 1e-5
assert all(b["sleeping"] for b in hit[-1]["dynamic"])
assert all(row["dynamic"] == hit[-1]["dynamic"] for row in hit[-90:])

with TemporaryDirectory() as tmp:
    path = Path(tmp) / "edit.voxreplay"
    header = "voxics-replay 1\nscene toy-building-v1\nuntil 10\n"
    # Change only the second edit. The already settled lower deck must
    # preserve its exact pose and sleep, not wake on a scheduled impact.
    path.write_text(header.replace("until 10", "until 540") + "cut 30 4 10 2\ncut 210 9 21 1\n")
    mixed = [r for r in map(json.loads, trace(path, 4, True).splitlines()) if r["event"] == "step"]
    assert len(mixed) == 540 and mixed[:210] == hit[:210]
    assert all(r["source"]["cells"] == 801 and r["dynamic"] == [old] and
               not r["contact_wake_events"] and not r["dynamic_impulse_pairs"] for r in mixed[210:])
    # The upper A edit can come first and can move to a new boundary.
    path.write_text(header + "cut 3 9 20 2\n")
    steps = [r for r in map(json.loads, trace(path).splitlines()) if r["event"] == "step"]
    assert [r["source_tick"] for r in steps if r["automatic_cut"]] == [3]
    assert tuple(steps[3]["automatic_cut"]) == B[1] and steps[3]["released"] == [2]
    assert {v[3] for v in steps[3]["dynamic"][0]["voxels"]} == {0x1001}
    for bad in ("cut 3 9 10 2", "cut 3 14 20 2", "cut 3 0 0 0", "cut 10 4 10 2",
                "cut 1 4 10 2\ncut 2 4 11 1", "cut 3 4 10 2\ncut 3 9 20 2",
                "cut 5 4 10 2\ncut 2 9 20 2", "cut-a 1", "capacity-b 12", "cut 2 4 10"):
        path.write_text(header + bad + "\n")
        run = call(path)
        assert (run.returncode, run.stdout) == (2, b"") and run.stderr.startswith(b"input error:"), bad
print("PASS: two 540-step building receipts, 1/4 workers, reset, trim control, upper-first edit and input rejection.")
