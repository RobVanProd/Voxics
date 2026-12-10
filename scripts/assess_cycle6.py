#!/usr/bin/env python3
"""Assess the explicit Cycle 6 floor without rewriting legacy gate evidence."""
import argparse
import csv
import hashlib
import json
import math
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]


def read_rows(path):
    with path.open(newline='') as handle:
        return list(csv.DictReader(handle))


def assess(prefix, reference=None):
    result_path = prefix.with_suffix('.json')
    csv_path = prefix.with_suffix('.csv')
    data = json.loads(result_path.read_text())
    rows = read_rows(csv_path)
    complete_rows = len(rows) == 360 and [int(r['tick']) for r in rows] == list(range(1, 361))
    sat = max((float(r['oracle_max_overlap_m']) for r in rows), default=None)
    floor = max((float(r['floor_intrusion_m']) for r in rows), default=None)
    by_tick = {int(row['tick']): row for row in rows}
    sleeping = int(by_tick[300]['sleeping']) if 300 in by_tick else None
    sleeping_6s = int(by_tick[360]['sleeping']) if 360 in by_tick else None
    checks = {
        'unchanged_fixture': data['fixture'] == 'infinite-plane-v2' and data['bodies'] == 216
            and data['seed'] == 1448040521 and data['fixture_eligible'],
        'complete_360_rows': complete_rows and data['complete'] and data['completed_ticks'] == 360
            and data['fault'] == '',
        'fixed_timestep_and_observation_times': math.isclose(data['fixed_dt_s'], 1/60, rel_tol=0, abs_tol=1e-12)
            and all(math.isclose(float(row['simulation_s']), int(row['tick'])/60, rel_tol=0, abs_tol=1e-12) for row in rows),
        'finite_state': data['all_state_finite'],
        'sat_le_27mm': sat is not None and sat <= .027,
        'sleeping_ge_97pct_at_5s': sleeping is not None and sleeping >= 210,
        'existing_floor_25mm_limit': floor is not None and floor <= .025,
        'existing_anchor_25mm_limit': data['max_contact_penetration_m'] <= .025,
        'no_complete_floor_crossing': not data['floor_tunneling_detected'],
        'exact_reset': data['reset_exact'],
        'replay_360': data['replay_bit_identical'] and data['replay_compared_ticks'] == 360,
        'one_discovery_per_substep': data['architecture_pass'],
        'correction_caps': data['position_correction_caps_pass'],
    }
    reference_result = None
    if reference:
        previous = read_rows(reference)
        reference_data = json.loads(reference.with_suffix('.json').read_text())
        same_config = all(data[key] == reference_data[key] for key in ('fixture', 'bodies', 'seed', 'substeps'))
        initial_equal = data['initial_state_hash'] == reference_data['initial_state_hash']
        checks['reference_physical_configuration'] = same_config
        checks['reference_initial_state_hash'] = initial_equal
        pairs = list(zip(rows, previous))
        matches = sum(a['tick'] == b['tick'] and a['state_hash'] == b['state_hash'] for a, b in pairs)
        equal = complete_rows and len(previous) == 360 and matches == 360
        checks['reference_360_hashes'] = equal
        reference_result = {'file': str(reference), 'sha256': hashlib.sha256(reference.read_bytes()).hexdigest(),
                            'compared_ticks': len(pairs), 'matching_hashes': matches,
                            'initial_state_hash_equal': initial_equal, 'physical_configuration_equal': same_config,
                            'pass': equal and initial_equal and same_config,
                            'first_mismatch_tick': next((int(a['tick']) for a, b in pairs
                                if a['tick'] != b['tick'] or a['state_hash'] != b['state_hash']), None)}
    correctness = all(checks.values())
    timing = checks['complete_360_rows'] and data['physics_ms']['max'] < 4.5
    return {
        'contract': 'cycle6-user-authorized-provisional-correctness-v1',
        'engine_result_file': str(result_path),
        'engine_result_sha256': hashlib.sha256(result_path.read_bytes()).hexdigest(),
        'csv_sha256': hashlib.sha256(csv_path.read_bytes()).hexdigest(),
        'checks': checks,
        'provisional_correctness_pass': correctness,
        'timing_max_lt_4_5_ms': timing,
        'cycle6_gate_pass': correctness and timing,
        'historical_strict_gate_pass': data['pass'],
        'reference_comparison': reference_result,
        'threads': data['threads'], 'substeps': data['substeps'],
        'max_sat_m_full_precision': sat, 'max_floor_m_full_precision': floor,
        'floor_change_from_cycle5_mm': None if floor is None else (floor - .006022347430933501) * 1000,
        'completed_ticks': data['completed_ticks'], 'fault': data['fault'],
        'sleeping_at_5s': sleeping, 'sleeping_at_6s': sleeping_6s,
        'terminal_sleeping': data['final_sleeping'],
        'sleeping_fraction_at_5s': None if sleeping is None else sleeping / 216,
        'warm_hit_rate': data['contact_coherence']['warm_hit_rate'],
        'physics_ms': data['physics_ms'], 'narrowphase_percent': data['narrowphase_percent'],
        'performance_work': data.get('performance_work'),
        'scope': 'The explicit user floor is assessed separately from the unchanged legacy gate. '
                 'Floor change and warm reuse are reported. Reference hashes compare fixed physical '
                 'configuration only; changing substeps requires its own reference.',
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--label', required=True)
    parser.add_argument('--reference', type=Path)
    parser.add_argument('--require-performance', action='store_true')
    args = parser.parse_args()
    if not args.label or any(c not in 'abcdefghijklmnopqrstuvwxyz0123456789-_' for c in args.label):
        parser.error('invalid evidence label')
    prefix = ROOT / 'reports' / args.label
    output = Path(str(prefix) + '-cycle6.json')
    if output.exists():
        parser.error('assessment evidence already exists')
    reference = args.reference
    if reference and not reference.is_absolute():
        reference = ROOT / reference
    result = assess(prefix, reference)
    output.write_text(json.dumps(result, indent=2, allow_nan=False) + '\n')
    print(json.dumps(result, indent=2, allow_nan=False))
    return 0 if result['cycle6_gate_pass' if args.require_performance else 'provisional_correctness_pass'] else 1


if __name__ == '__main__':
    sys.exit(main())
