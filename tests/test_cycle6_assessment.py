"""Contract checks using archived observations; this file never runs physics."""

import copy
import csv
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location(
    "voxics_cycle6_assessment", ROOT / "scripts" / "assess_cycle6.py"
)
ASSESSMENT = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(ASSESSMENT)


class Cycle6AssessmentContract(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.archived_result = json.loads(
            (ROOT / "reports" / "cycle5-attempt3-gate1.json").read_text()
        )
        with (ROOT / "reports" / "cycle5-attempt3-gate1.csv").open(newline="") as handle:
            reader = csv.DictReader(handle)
            cls.fieldnames = reader.fieldnames
            cls.archived_rows = list(reader)

    def setUp(self):
        self.directory = tempfile.TemporaryDirectory(prefix="voxics-cycle6-assessment-")
        self.addCleanup(self.directory.cleanup)
        self.root = Path(self.directory.name)

    def fixture(self, name="run", result=None, rows=None):
        prefix = self.root / name
        data = copy.deepcopy(self.archived_result if result is None else result)
        observations = copy.deepcopy(self.archived_rows if rows is None else rows)
        prefix.with_suffix(".json").write_text(json.dumps(data, allow_nan=False))
        with prefix.with_suffix(".csv").open("w", newline="") as handle:
            writer = csv.DictWriter(handle, fieldnames=self.fieldnames)
            writer.writeheader()
            writer.writerows(observations)
        return prefix

    def test_authorized_floor_accepts_archived_correctness_without_relabeling_legacy_gate(self):
        result = ASSESSMENT.assess(self.fixture())
        self.assertTrue(result["provisional_correctness_pass"])
        self.assertFalse(result["historical_strict_gate_pass"])
        self.assertFalse(result["timing_max_lt_4_5_ms"])
        self.assertFalse(result["cycle6_gate_pass"])
        self.assertEqual(result["sleeping_at_5s"], 210)
        self.assertEqual(result["sleeping_at_6s"], 210)
        self.assertAlmostEqual(result["sleeping_fraction_at_5s"], 210 / 216)

    def test_sat_limit_is_inclusive_and_rejects_an_actual_exceedance(self):
        for depth, expected in ((0.027, True), (0.0270001, False)):
            with self.subTest(depth=depth):
                rows = copy.deepcopy(self.archived_rows)
                rows[33]["oracle_max_overlap_m"] = repr(depth)
                data = copy.deepcopy(self.archived_result)
                data["max_independent_voxel_overlap_m"] = depth
                result = ASSESSMENT.assess(self.fixture("sat", data, rows))
                self.assertEqual(result["provisional_correctness_pass"], expected)
                self.assertEqual(result["max_sat_m_full_precision"], depth)

    def test_209_sleepers_at_five_seconds_fails_even_if_six_seconds_has_210(self):
        rows = copy.deepcopy(self.archived_rows)
        rows[299]["sleeping"] = "209"
        rows[299]["active"] = "7"
        data = copy.deepcopy(self.archived_result)
        data["sleeping_at_300"] = 209
        result = ASSESSMENT.assess(self.fixture(result=data, rows=rows))
        self.assertFalse(result["provisional_correctness_pass"])
        self.assertEqual(result["sleeping_at_5s"], 209)
        self.assertEqual(result["sleeping_at_6s"], 210)

    def test_replay_mismatch_fails(self):
        data = copy.deepcopy(self.archived_result)
        data["replay_bit_identical"] = False
        data["first_replay_mismatch_tick"] = 217
        result = ASSESSMENT.assess(self.fixture(result=data))
        self.assertFalse(result["provisional_correctness_pass"])

    def test_reference_accepts_matching_initial_configuration_and_all_360_hashes(self):
        reference = self.fixture("reference")
        result = ASSESSMENT.assess(self.fixture(), reference.with_suffix(".csv"))
        self.assertTrue(result["provisional_correctness_pass"])
        self.assertTrue(result["reference_comparison"]["pass"])
        self.assertEqual(result["reference_comparison"]["matching_hashes"], 360)

    def test_reference_rejects_initial_state_mismatch_despite_matching_step_hashes(self):
        reference = self.fixture("reference")
        data = copy.deepcopy(self.archived_result)
        data["initial_state_hash"] = str(int(data["initial_state_hash"]) + 1)
        result = ASSESSMENT.assess(
            self.fixture(result=data), reference.with_suffix(".csv")
        )
        self.assertFalse(result["provisional_correctness_pass"])

    def test_reference_rejects_substep_mismatch_despite_matching_step_hashes(self):
        reference = self.fixture("reference")
        data = copy.deepcopy(self.archived_result)
        data["substeps"] = 2
        result = ASSESSMENT.assess(
            self.fixture(result=data), reference.with_suffix(".csv")
        )
        self.assertFalse(result["provisional_correctness_pass"])

    def test_reference_reports_a_post_step_hash_mismatch(self):
        reference = self.fixture("reference")
        rows = copy.deepcopy(self.archived_rows)
        rows[216]["state_hash"] = str(int(rows[216]["state_hash"]) + 1)
        result = ASSESSMENT.assess(
            self.fixture(rows=rows), reference.with_suffix(".csv")
        )
        self.assertFalse(result["provisional_correctness_pass"])
        self.assertFalse(result["reference_comparison"]["pass"])
        self.assertEqual(result["reference_comparison"]["matching_hashes"], 359)
        self.assertEqual(result["reference_comparison"]["first_mismatch_tick"], 217)

    def test_fixed_tick_duration_and_observed_five_second_time_are_checked(self):
        data = copy.deepcopy(self.archived_result)
        data["fixed_dt_s"] = 1 / 30
        self.assertFalse(
            ASSESSMENT.assess(self.fixture("wrong_dt", result=data))[
                "provisional_correctness_pass"
            ]
        )
        rows = copy.deepcopy(self.archived_rows)
        rows[299]["simulation_s"] = "4.999"
        self.assertFalse(
            ASSESSMENT.assess(self.fixture("wrong_time", rows=rows))[
                "provisional_correctness_pass"
            ]
        )

    def test_incomplete_and_empty_runs_report_only_observed_sample_times(self):
        for count in (0, 280, 300, 320):
            with self.subTest(completed_ticks=count):
                rows = copy.deepcopy(self.archived_rows[:count])
                data = copy.deepcopy(self.archived_result)
                data["complete"] = False
                data["completed_ticks"] = count
                data["fault"] = "synthetic observation-prefix interruption"
                data["replay_bit_identical"] = False
                data["replay_compared_ticks"] = count
                data["final_sleeping"] = int(rows[-1]["sleeping"]) if rows else 0
                result = ASSESSMENT.assess(self.fixture("prefix", data, rows))
                self.assertFalse(result["provisional_correctness_pass"])
                self.assertFalse(result["cycle6_gate_pass"])
                self.assertFalse(result["checks"]["complete_360_rows"])
                self.assertEqual(result["sleeping_at_5s"], 210 if count >= 300 else None)
                self.assertIsNone(result["sleeping_at_6s"])
                if count < 300:
                    self.assertIsNone(result["sleeping_fraction_at_5s"])
                if count == 0:
                    self.assertIsNone(result["max_sat_m_full_precision"])
                    self.assertIsNone(result["max_floor_m_full_precision"])


if __name__ == "__main__":
    unittest.main(verbosity=2)
