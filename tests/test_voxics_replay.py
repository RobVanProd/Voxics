#!/usr/bin/env python3
"""Black-box checks for the optional authored voxel replay executable."""
import csv
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest


class ReplayCLI(unittest.TestCase):
    def launch(self, filename, *args):
        return subprocess.run(
            [str(REPLAY), str(filename), *args], capture_output=True, timeout=25
        )

    def program(self, contents, *args):
        file = self.work / "replay-input.txt"
        file.write_bytes(contents)
        return self.launch(file, *args)

    def decode(self, result, code=0):
        self.assertEqual(result.returncode, code, result.stderr.decode("utf8", errors="replace"))
        self.assertEqual(result.stderr, b"")
        return [json.loads(row) for row in result.stdout.splitlines()]

    def setUp(self):
        tempdir = tempfile.TemporaryDirectory()
        self.addCleanup(tempdir.cleanup)
        self.work = Path(tempdir.name)

    def test_checked_in_program_matches_native_staged_wall_and_worker_counts(self):
        result = self.launch(EXAMPLE)
        rows = self.decode(result)
        for args in ((), ("--threads", "4")):
            other = self.launch(EXAMPLE, *args)
            self.assertEqual(other.returncode, 0, other.stderr)
            self.assertEqual(other.stdout, result.stdout)
        self.assertEqual(rows[0]["scene"], "staged-wall-v1")
        self.assertEqual(rows[0]["schema"], 1)
        frames = {r["tick"]: r for r in rows if r["event"] == "frame"}
        cuts = {r["tick"]: r for r in rows if r["event"] == "cut"}
        self.assertEqual(list(frames), list(range(40, 331)))
        self.assertEqual(list(cuts), [40, 60, 140])
        self.assertEqual([r["wall_cells"] for r in cuts.values()], [487, 422, 357])
        self.assertEqual([r["released"] for r in cuts.values()], [[], [3], [4]])
        self.assertTrue(all(r["status"] == "applied" for r in cuts.values()))
        self.assertEqual(rows[-1], {"event": "end", "tick": 330, "rejected": False})
        rubble = [r for r in frames[330]["dynamic"] if r["id"] in (3, 4)]
        self.assertEqual([r["cells"] for r in rubble], [64, 64])
        self.assertTrue(all(r["sleeping"] for r in rubble))
        self.assertAlmostEqual(rubble[0]["com"][1], .2, delta=.025)
        self.assertAlmostEqual(rubble[1]["com"][1], .2, delta=.025)

        # Independent entry point: pre-existing acceptance witness writes all rubble
        # step/event digests. Its branch and assert logic is not in the replay driver.
        ref = self.work / "reference.csv"
        acceptance = subprocess.run([str(REFERENCE), str(ref)], capture_output=True, timeout=25)
        self.assertEqual(acceptance.returncode, 0, acceptance.stdout + acceptance.stderr)
        with ref.open(newline="") as stream:
            samples = list(csv.DictReader(stream))
        self.assertEqual(len(samples), 463)
        for r in samples:
            t = int(r["tick"])
            actual = frames[t]["state_hash"] if r["phase"] == "step" else cuts[t]["after_hash"]
            self.assertEqual(actual, r["state_hash"], (t, r["phase"]))

    def test_empty_cell_noop_and_atomic_rejected_cuts_do_not_change_simulation(self):
        plain = self.decode(self.launch(EXAMPLE))
        mixed = HEADER + b"until 330\n" + b"""cut 40 8 10 0
cut 40 8 10 0
cut 40 8 0 0
cut 40 -1 0 0
cut 60 4 7 1
cut 60 4 7 1
cut 140 19 7 1
"""
        result = self.program(mixed)
        traced = self.decode(result, code=3)
        parallel = self.program(mixed, "--threads", "4")
        self.assertEqual(parallel.returncode, 3)
        self.assertEqual(parallel.stdout, result.stdout)
        self.assertEqual(
            [r for r in traced if r["event"] == "frame"],
            [r for r in plain if r["event"] == "frame"]
        )
        cuts = [r for r in traced if r["event"] == "cut"]
        self.assertEqual(
            [(c["status"], c["reason"]) for c in cuts],
            [("applied", "none"), ("noop", "already-empty"), ("rejected", "anchor"),
             ("rejected", "out-of-bounds"), ("applied", "none"), ("noop", "already-empty"),
             ("applied", "none")]
        )
        self.assertEqual([r["tick"] for r in cuts[:4]], [40]*4)
        for c in cuts:
            if c["status"] == "applied":
                self.assertNotEqual(c["after_hash"], c["before_hash"])
            else:
                self.assertEqual(c["after_hash"], c["before_hash"])
                self.assertFalse(c["released"])
        self.assertEqual(traced[-1], {"event": "end", "tick": 330, "rejected": True})

        noop = self.decode(self.program(
            b"# windows line endings\r\n" + HEADER + b"until 41\r\ncut 40 0 0 0 # air\r\n"
        ))
        self.assertTrue(any(r.get("status") == "noop" for r in noop))
        self.assertFalse(noop[-1]["rejected"])
        blank = self.decode(self.program(HEADER + b"until 41\n"))
        self.assertEqual([r for r in noop if r["event"] == "frame"],
                         [r for r in blank if r["event"] == "frame"])

    def test_malformed_input_is_rejected_before_any_step_or_output(self):
        invalid = {
            "version": b"voxics-replay 2\nscene staged-wall-v1\nuntil 99\n",
            "scene": b"voxics-replay 1\nscene fake\nuntil 99\n",
            "missing header": HEADER,
            "negative tick": HEADER + b"until 99\ncut -1 8 10 0\n",
            "cut before start": HEADER + b"until 99\ncut 39 8 10 0\n",
            "end too early": HEADER + b"until 40\n",
            "end too high": HEADER + b"until 601\n",
            "cut at end": HEADER + b"until 99\ncut 99 8 10 0\n",
            "overflow": HEADER + b"until 99\ncut 40 2147483648 10 0\n",
            "nondecimal": HEADER + b"until 99\ncut 40 8x 10 0\n",
            "extra": HEADER + b"until 99\ncut 40 8 10 0 extra\n",
            "decreasing": HEADER + b"until 99\ncut 60 4 7 1\ncut 40 8 10 0\n",
            "bad late edit": HEADER + b"until 99\ncut 40 8 10 0\nreset 44\n",
            "command cap": HEADER + b"until 99\n" + b"cut 40 8 10 0\n"*65,
            "byte cap": b"#" + b"x"*32768,
            "binary": HEADER + b"until 99\ncut 40 8\x00 10 0\n",
        }
        for name, data in invalid.items():
            with self.subTest(name=name):
                result = self.program(data)
                self.assertEqual(result.returncode, 2)
                self.assertEqual(result.stdout, b"")
                self.assertIn(b"input error:", result.stderr)
        for bits in (("9",), ("0",), ("foo",)):
            result = self.launch(EXAMPLE, "--threads", *bits)
            self.assertEqual(result.returncode, 2)
            self.assertEqual(result.stdout, b"")
        for path in (self.work, self.work / "does-not-exist"):
            result = self.launch(path)
            self.assertEqual(result.returncode, 2)
            self.assertEqual(result.stdout, b"")


if __name__ == "__main__":
    REPLAY, REFERENCE, EXAMPLE = (Path(x).resolve() for x in sys.argv[1:])
    HEADER = b"voxics-replay 1\nscene staged-wall-v1\n"
    unittest.main(argv=[sys.argv[0]], verbosity=2)
