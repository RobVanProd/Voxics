"""Exercise the explicit, fixed native batch replay without changing legacy grammar."""
import json
import subprocess
import sys
import unittest

exe = sys.argv[1]
sys.argv = [sys.argv[0]]


def run(*args):
    return subprocess.run([exe, *args], capture_output=True, text=True, check=False)


class BatchCheckpoint(unittest.TestCase):
    def verify_rows(self, case, result):
        self.assertIn(result.returncode, (0, 3), result.stderr)
        self.assertEqual(result.stderr, "")
        rows = [json.loads(line) for line in result.stdout.splitlines()]
        header = rows[0]
        self.assertEqual(header["event"], "header")
        self.assertEqual(header["scene"], "toy-support-batch-v1")
        self.assertEqual(header["case"], case)
        boundary = header["boundary_tick"]
        self.assertEqual(boundary, 20)
        compact = case in ("settled", "late-reject")
        self.assertEqual(header["end_tick"], 260 if compact else 600)

        def extract(kind):
            return [x for x in rows if x["event"] == kind]

        authored = extract("authored_edit")
        self.assertEqual([a["source"] for a in authored], [1, 2, 3])
        for a in authored:
            self.assertEqual(a["tick"], boundary)
            self.assertNotEqual(a["before_hash"], a["after_hash"])
        self.assertEqual([a["after_hash"] for a in authored[:-1]], [a["before_hash"] for a in authored[1:]])
        self.assertEqual(extract("snapshot"), [{
            "event": "snapshot", "tick": boundary, "before_hash": authored[-1]["after_hash"],
            "baseline_hash": header["baseline_hash"],
        }])
        if case == "late-reject":
            reject = extract("rejection")
            self.assertEqual(len(reject), 1)
            self.assertEqual(reject[0]["before_hash"], reject[0]["after_hash"])
            self.assertEqual(reject[0]["tick"], boundary)
            self.assertEqual(reject[0]["reason"], "cannot apply impulse to static body")
            self.assertEqual(reject[0]["body_count"], 4)
            retry = extract("retry")
            self.assertEqual(retry, [{"event": "retry", "tick": boundary, "state_hash": header["baseline_hash"]}])
            self.assertLess(rows.index(reject[0]), rows.index(retry[0]))
            self.assertLess(rows.index(retry[0]), rows.index(extract("support")[0]))
        else:
            self.assertEqual(extract("rejection"), [])
            self.assertEqual(extract("retry"), [])

        supports = extract("support")
        self.assertEqual([x["source"] for x in supports], [1, 2, 3])
        self.assertEqual([x["released"] for x in supports], [[4], [5], []])
        self.assertEqual([x["opened"] for x in supports[:2]], [[5, 6, 2] if compact else [1, 4, 4]] * 2)
        self.assertIsNone(supports[2]["opened"])
        for x in supports:
            self.assertEqual((x["source_tick"], x["native_tick"], x["load"]), (20, 21, 12))
        self.assertEqual([x["retained_cells"] for x in supports], ([8, 8, 21] if compact else [3455, 3455, 21]))

        frames = extract("frame")
        self.assertEqual([x["tick"] for x in frames], list(range(boundary + 1, header["end_tick"] + 1)))
        self.assertTrue(all(x["state_hash"] == frames[0]["state_hash"] for x in supports))
        for x in frames:
            self.assertEqual([body["id"] for body in x["moving"]], [4, 5])
            self.assertEqual([body["cells"] for body in x["moving"]], [12, 12])
            self.assertEqual([b["mask_hash"] for b in x["moving"]], [b["mask_hash"] for b in frames[0]["moving"]])
        collisions = extract("collision")
        self.assertTrue(any(x["analytic_rows"] > 0 for x in collisions))
        self.assertTrue(all(x["kind"] == "native_contact_rows" and
                            (x["peak_rows"] or x["analytic_rows"] or x["dynamic_pairs"]) for x in collisions))
        self.assertTrue(all(x["dynamic_pairs"] == x["dynamic_impulse_pairs"] == 0 for x in collisions))
        self.assertGreater(collisions[0]["tick"], boundary + 1)

        end = rows[-2]
        self.assertEqual((end["event"], end["tick"], end["state_hash"]),
                         ("end", frames[-1]["tick"], frames[-1]["state_hash"]))
        self.assertEqual(end["collision_ticks"], len(collisions))
        self.assertEqual(end["settle_status"], "verified" if end["settled_frames"] >= 30 else "not-observed")
        self.assertEqual(result.returncode, 0 if end["settle_status"] == "verified" else 3)
        if compact:
            self.assertEqual(end["settle_status"], "verified")
            self.assertEqual(len(extract("settled")), 1)
            start = extract("settled")[0]
            self.assertEqual(start["tick"], start["sleep_start"] + 29)
            self.assertEqual(start["ids"], [4, 5])
            self.assertGreater(start["tick"], collisions[0]["tick"])
            stationary = [x["moving"] for x in frames if x["tick"] >= start["sleep_start"]]
            self.assertTrue(all(v == stationary[0] for v in stationary))
            self.assertTrue(all(b["sleeping"] for b in frames[-1]["moving"]))
        self.assertEqual(rows[-1], {
            "event": "verification", "reset_tick": boundary, "reset_hash": header["baseline_hash"],
            "final_hash": frames[-1]["state_hash"], "byte_exact_reversed_replay": True,
        })

    def test_whole_tape_same_for_both_policies_and_worker_counts(self):
        for case in ("settled", "both", "mixed", "late-reject"):
            with self.subTest(case=case):
                original = run("--batch-checkpoint", case, "serial", "--threads", "1")
                self.verify_rows(case, original)
                for schedule, workers in (("serial", "4"), ("reuse", "1"), ("reuse", "4")):
                    result = run("--batch-checkpoint", case, schedule, "--threads", workers)
                    self.assertEqual((result.returncode, result.stdout, result.stderr),
                                     (original.returncode, original.stdout, original.stderr))

    def test_opt_in_settles_large_slabs_and_preserves_compact_control(self):
        flag = "--research-floor-support"
        for case in ("both", "mixed"):
            with self.subTest(case=case):
                stock = run("--batch-checkpoint", case, "serial")
                self.verify_rows(case, stock)
                self.assertEqual(stock.returncode, 3)
                self.assertNotIn("floor_support_admission", stock.stdout)
                opt_in = run("--batch-checkpoint", case, "serial", flag)
                self.verify_rows(case, opt_in)
                self.assertEqual(opt_in.returncode, 0)
                rows = [json.loads(line) for line in opt_in.stdout.splitlines()]
                self.assertEqual(sum(row["count"] for row in rows
                                     if row["event"] == "floor_support_admission"), 2)
                self.assertEqual([row for row in rows if row["event"] == "settled"],
                                 [{"event": "settled", "tick": 400, "sleep_start": 371, "ids": [4, 5]}])
                frames = [row["moving"] for row in rows
                          if row["event"] == "frame" and row["tick"] >= 371]
                self.assertEqual(len(frames), 230)
                self.assertTrue(all(body["sleeping"] for body in frames[0]))
                self.assertTrue(all(frame == frames[0] for frame in frames))
                for policy, workers in (("serial", "4"), ("reuse", "1"), ("reuse", "4")):
                    replay = run("--batch-checkpoint", case, policy, flag, "--threads", workers)
                    self.assertEqual((replay.returncode, replay.stdout, replay.stderr),
                                     (opt_in.returncode, opt_in.stdout, opt_in.stderr))
        for case in ("settled", "late-reject"):
            stock = run("--batch-checkpoint", case, "reuse", "--threads", "4")
            opt_in = run("--batch-checkpoint", case, "reuse", "--threads", "4", flag)
            self.assertEqual((opt_in.returncode, opt_in.stdout, opt_in.stderr),
                             (stock.returncode, stock.stdout, stock.stderr))

    def test_invalid_flags_are_not_replay_inputs_or_partial_transcripts(self):
        self.assertEqual(run("--help").stdout, "usage: voxics_replay <input-file> [--threads 1..8]\n")
        self.assertEqual(run("--batch-checkpoint", "--help").returncode, 0)
        for args in ((), ("unknown", "reuse"), ("settled", "other"),
                     ("settled", "reuse", "--threads", "8"), ("settled", "reuse", "--support-cache"),
                     ("both", "serial", "--research-floor-support", "--research-floor-support"),
                     ("both", "serial", "--threads", "1", "--threads", "4"),
                     ("both", "serial", "--research-floor-support", "--threads"),
                     ("both", "serial", "--research-floor-support", "true")):
            p = run("--batch-checkpoint", *args)
            self.assertEqual(p.returncode, 2)
            self.assertEqual(p.stdout, "")
            self.assertIn("usage:", p.stderr)


if __name__ == "__main__":
    unittest.main()
