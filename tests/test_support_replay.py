"""User-level acceptance for the optional toy-support-v1 scene."""
import csv
import json
import math
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

CLI, REFERENCE, EXAMPLES = map(Path, sys.argv[1:])
A, B = [2, 6, 2], [5, 6, 2]


def call(scene, workers=1, cached=False):
    args=[CLI, scene, "--threads", str(workers)]
    if cached:
        args.append("--support-cache")
    return subprocess.run(args, check=False, capture_output=True)


def decode(run):
    assert run.returncode == 0 and not run.stderr, run.stderr.decode(errors="replace")

    def bad_number(token):
        raise ValueError("nonfinite JSON number: " + token)

    return [json.loads(line, parse_constant=bad_number) for line in run.stdout.splitlines()]


def loads(step):
    return {tuple(link["cell"]): abs(link["signed_load"]) for link in step["graph"]["links"]}


def steps(rows):
    return [row for row in rows if row["event"] == "step"]


def cuts(rows):
    return [row for row in rows if row["event"] == "cut"]


def floats(row, columns):
    return [float(row[key]) for key in columns.split()]


def body_matches(body, old):
    assert body["id"] == int(old["body"])
    assert body["cells"] == int(old["cells"])
    assert body["sleeping"] == bool(int(old["sleeping"]))
    assert body["com"] == floats(old, "com_x com_y com_z")
    assert body["grid_position"] == floats(old, "grid_x grid_y grid_z")
    assert body["orientation"] == floats(old, "qw qx qy qz")
    assert body["velocity"][1] == float(old["vy"])


def geometry_matches(observed, reference):
    assert len(reference) == observed["cells"]
    assert observed["voxels"] == [
        [int(cell[k]) for k in ("cell_x", "cell_y", "cell_z", "packed")] for cell in reference
    ]
    assert observed["grid_position"] == floats(reference[0], "grid_x grid_y grid_z")
    assert observed["orientation"] == floats(reference[0], "qw qx qy qz")
    assert observed["edge"] == float(reference[0]["edge"])


def compare_to_reference(new, prior, geo):
    step_rows = steps(new)
    assert len(step_rows) == len(prior) == 220
    root = new[1]["source"]
    assert new[1]["tick"] == 0 and root["cells"] == len(root["voxels"]) == 22
    geometry_matches(root, geo["source-initial"])
    assert set((x, y, z) for x, y, z, _ in root["voxels"]) >= {tuple(A), tuple(B), (2, 7, 2)}
    previous = new[1]["state_hash"]
    edits = {row["source_tick"]: row for row in cuts(new)}
    for n, old in zip(step_rows, prior):
        assert n["source_tick"] == int(old["source_tick"])
        assert n["tick"] == int(old["tick"]) == n["source_tick"] + 1
        assert n["state_hash"] == old["state_hash"]
        assert n["source"]["cells"] == int(old["source_cells"])
        assert len(n["graph"]["links"]) == int(old["links"])
        assert n["graph"]["rooted_reaction"] == float(old["reaction"])
        assert n["graph"]["max_balance_residual"] == float(old["residual"])
        load = loads(n)
        assert load.get(tuple(A), 0) == float(old["load_A"])
        assert load.get(tuple(B), 0) == float(old["load_B"])
        manual = edits.get(n["source_tick"])
        assert bool(manual) == bool(int(old["manual_A"]))
        if manual:
            assert (manual["cell"], manual["kind"], manual["released"]) == (A, "authored", [])
            assert (manual["before_source_cells"], manual["after_source_cells"]) == (22, 21)
            assert manual["before_hash"] == previous != manual["after_hash"]
            assert n["before_hash"] == manual["after_hash"]
        else:
            assert n["before_hash"] == previous
        if int(old["auto_B"]):
            assert n["automatic_cut"] == B and n["released"] == [2]
            chunk, = n["dynamic"]
            assert chunk["grid_dimensions"] == [4, 1, 3]
            assert len(chunk["voxels"]) == 12 and {c[3] for c in chunk["voxels"]} == {0xc01}
            assert len(n["source"]["voxels"]) == 8 and {c[3] for c in n["source"]["voxels"]} == {0x401}
            geometry_matches(n["source"], geo["retained-anchor"])
            geometry_matches(chunk, geo["released-mask"])
        else:
            assert n["automatic_cut"] is None and n["released"] == []
        if n["dynamic"]:
            observed, = n["dynamic"]
        else:
            observed = n["source"]
        assert all(math.isfinite(f) for f in observed["com"] + observed["orientation"] + observed["velocity"])
        body_matches(observed, old)
        # Static COM is rebuilt on a native split; use the original world-origin
        # invariant, not a new exact-equality rule for equivalent coordinates.
        assert math.dist(n["source"]["grid_position"], root["grid_position"]) < 1e-12
        previous = n["state_hash"]
    assert new[-1] == {"event": "end", "tick": 220, "state_hash": previous, "reset_verified": True}


def content(until=220, capacity=9, records=""):
    return f"voxics-replay 1\nscene toy-support-v1\nuntil {until}\ncapacity-b {capacity}\n{records}"


with TemporaryDirectory(prefix="voxics-support-replay-") as scratch:
    d = Path(scratch)
    native, geometry = (d / path for path in ("native.csv", "geometry.csv"))
    subprocess.run([REFERENCE, native, geometry], check=True, capture_output=True)
    with native.open(newline="") as stream:
        prior = list(csv.DictReader(stream))
    with geometry.open(newline="") as stream:
        masks = list(csv.DictReader(stream))
    trials = {}
    for profile, name in (("weak", "weak-redistributed"),
                          ("strong", "strong-redistributed"), ("held", "no-edit")):
        path = EXAMPLES / f"toy-support-{profile}.voxreplay"
        one = call(path)
        new = decode(one)
        four = call(path, 4)
        assert four.returncode == 0 and not four.stderr and four.stdout == one.stdout
        for workers in (1,4):
            cached = call(path, workers, cached=True)
            assert cached.returncode == 0 and not cached.stderr and cached.stdout == one.stdout
        assert new[0]["scene"] == "toy-support-v1" and new[0]["schema"] == 1
        geo = {}
        for mask in masks:
            if mask["case"] == name:
                geo.setdefault(mask["kind"], []).append(mask)
        compare_to_reference(new, [row for row in prior if row["case"] == name], geo)
        trials[profile] = new

    w, s, held = (steps(trials[k]) for k in ("weak", "strong", "held"))
    assert [[q["state_hash"] for q in seq[:20]] for seq in (w, s, held)].count(
        [q["state_hash"] for q in w[:20]]) == 3
    assert w[20]["automatic_cut"] == B and loads(w[20]) == {tuple(B): 12}
    assert s[20]["automatic_cut"] is None and loads(s[20]) == {tuple(B): 12}
    assert not cuts(trials["held"]) and loads(held[20]) == {tuple(A): 4, tuple(B): 8}
    assert next(row["tick"] for row in w if row["dynamic"] and row["dynamic"][0]["sleeping"]) == 134
    assert all(q["dynamic"] == w[-1]["dynamic"] for q in w[160:])
    assert all(not q["dynamic"] for q in s + held)

    control = d / "control.voxreplay"
    control.write_bytes(content(2, 12, "cut-a 0 # exact design capacity\n").replace("\n", "\r\n").encode())
    equality = steps(decode(call(control)))
    assert loads(equality[0]) == {tuple(B): 12}
    assert all(row["automatic_cut"] is None and row["source"]["cells"] == 21 for row in equality)
    control.write_text(content(2, 9, "cut-a 0\n"), encoding="ascii")
    moved = steps(decode(call(control)))
    assert (moved[0]["source_tick"], moved[0]["tick"], moved[0]["automatic_cut"]) == (0, 1, B)
    assert moved[0]["dynamic"][0]["com"] == w[20]["dynamic"][0]["com"]
    for capacity in (8, 24):
        control.write_text(content(1, capacity), encoding="ascii")
        edge, = steps(decode(call(control)))
        assert loads(edge) == {tuple(A): 4, tuple(B): 8} and edge["automatic_cut"] is None

    bad = [
        content().replace("voxics-replay 1", "voxics-replay 2"),
        content().replace("toy-support-v1", "toy-support-v2"),
        content(0), content(601), content(capacity=7), content(capacity=25),
        content(capacity="-9"), content(capacity="+9"), content(capacity="9.0"),
        content(capacity="NaN"), content(capacity="4294967296"), content(capacity="9 extra"),
        content().split("capacity-b")[0], content().replace("until 220\ncapacity-b 9", "capacity-b 9\nuntil 220"),
        content(records="capacity-b 13\n"), content(records="cut-a 220\n"), content(records="cut-a -1\n"),
        content(records="cut-a 0\ncut-a 1\n"), content(records="cut 20 2 6 2\n"),
        content(records="cut-b 20\n"), content(records="cut-a 20\nload 3\n"),
        content() + "# " + "x" * 32768, content() + "# \0", content() + "# é",
    ]
    for invalid in bad:
        control.write_bytes(invalid.encode())
        for cache in (False,True):
            outcome = call(control, cached=cache)
            assert (outcome.returncode, outcome.stdout) == (2, b""), invalid[:100]
            assert outcome.stderr.startswith(b"input error: ")
    assert call(EXAMPLES / "staged-wall.voxreplay", cached=True).returncode == 2

print("PASS: 660 prior native tuples with exact poses and hashes; in-process reset and 1/4 byte replay; "
      "authored/auto split receipts, capacity equality, moved boundary, and 24 malformed rejects.")
