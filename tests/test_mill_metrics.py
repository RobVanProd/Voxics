"""Check that publication, submission and complete-frame limits stay distinct."""
import contextlib
import io
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
from report_mill_frames import enforce, presentation, slowest_window, FRAME


def record():
    return dict(tick=1, transfers=52, world_revision=1, painted_tick=1, pose_tick=0,
                painted_revision=1, begin_ms=4, submitted_ms=19, frame_ms=16,
                physics_ms=7, render_ms=10, ownership_ms=2, surfaces_ms=4,
                ready_ms=7, tree_ms=2, early_render_ms=3, commit_wait_ms=.2,
                frame_to_commit_ms=8)


class Timing(unittest.TestCase):
    def test_window_on_custom_take(self):
        rows = [dict(tick=i, frame_ms=t) for i, t in enumerate((1, 8, 9, 1, 8, 9), 1)]
        self.assertEqual(slowest_window(rows), [])
        self.assertEqual(slowest_window(rows, 2), rows[1:3])
        self.assertEqual(slowest_window(rows, 6), rows)
        rows[-1]["frame_ms"] = 10
        self.assertEqual(slowest_window(rows, 2), rows[-2:])
        with self.assertRaises(ValueError):
            slowest_window(rows, 0)

    def validate(self, metric, **changes):
        row = record()
        row.update(changes)
        with contextlib.redirect_stdout(io.StringIO()):
            enforce(metric, [row], presentation([row]))

    def test_distinct_deadlines(self):
        for metric in ("ready", "commit", "submit", "frame"):
            self.validate(metric)
        with self.assertRaisesRegex(ValueError, "physics late"):
            self.validate("physics")
        late = dict(submitted_ms=23, frame_ms=20)
        self.validate("ready", frame_to_commit_ms=18, **late)
        with self.assertRaisesRegex(ValueError, "commit late"):
            self.validate("commit", frame_to_commit_ms=18, **late)
        self.validate("commit", **late)
        with self.assertRaisesRegex(ValueError, "submit late"):
            self.validate("submit", **late)
        self.validate("submit", frame_ms=19)
        with self.assertRaisesRegex(ValueError, "frame late"):
            self.validate("frame", frame_ms=19)

    def test_invalid_snapshots(self):
        for name, value in (("transfers", -1), ("painted_revision", 0), ("world_revision", 0),
                            ("painted_tick", 0), ("surfaces_ms", 1), ("tree_ms", 4),
                            ("frame_to_commit_ms", 6), ("frame_to_commit_ms", 16),
                            ("frame_ms", 14), ("commit_wait_ms", 11), ("early_render_ms", 11)):
            with self.subTest(field=name), self.assertRaises(ValueError):
                self.validate(None, **{name: value})

    def test_no_evidence_and_single_outlier(self):
        for metric in ("commit", "ready", "submit"):
            with self.assertRaises(ValueError):
                enforce(metric, [dict(transfers=0)], [])
        rows = [dict(revision=1, total_ms=FRAME)] * 100
        enforce("ready", rows, None)
        with self.assertRaisesRegex(ValueError, "1 of 101"):
            enforce("ready", rows + [dict(revision=2, total_ms=FRAME + 1e-6)], None)
        with self.assertRaises(ValueError):
            enforce("frame", rows, None)


if __name__ == "__main__":
    unittest.main()
