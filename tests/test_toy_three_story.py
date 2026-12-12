"""Freeze the first three-story diagnostic, including its missing cascade."""
import json
from pathlib import Path
import subprocess
import sys

binary, examples = map(Path, sys.argv[1:])


def run(suffix, threads):
    return subprocess.check_output([
        str(binary), str(examples / f"toy-three-story{suffix}.voxreplay"),
        "--threads", str(threads),
    ])


def inspect(suffix, releases, remaining, children, first_impulse):
    trace = run(suffix, 1)
    assert trace == run(suffix, 4), "different worker-count replay"
    events = [json.loads(line) for line in trace.splitlines()]
    assert events[0]["scene"] == "toy-three-story-v1"
    assert events[1]["source"]["cells"] == 1230
    steps = [event for event in events if event["event"] == "step"]
    assert [step["tick"] for step in steps] == list(range(1, 541))
    assert events[-1]["reset_verified"] is True
    assert [step["tick"] for step in steps if step["released"]] == releases
    assert steps[-1]["source"]["cells"] == remaining
    assert len(steps[-1]["dynamic"]) == children
    assert all(body["sleeping"] for body in steps[-1]["dynamic"])
    assert next((s["tick"] for s in steps if s["dynamic_impulse_pairs"]), None) == first_impulse
    if children:
        assert all(
            step["dynamic"] == steps[-1]["dynamic"] for step in steps[-21:]
        ), "final rubble is not stationary"


if not __debug__:
    raise RuntimeError("Run without Python -O so assertions are enabled.")
inspect("", [31], 1132, 1, None)
inspect("-trim", [], 1229, 0, None)
inspect("-staged", [31, 49, 67], 936, 3, 56)
print("PASS: native three-story diagnostic and matched controls; single-edit cascade remains open")
