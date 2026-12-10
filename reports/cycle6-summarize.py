#!/usr/bin/env python3
"""Summarize archived Cycle 6 measurements without executing the engine."""
import csv
import hashlib
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
REPORTS = ROOT / 'reports'

def read_run(label):
    prefix = REPORTS / label
    raw = prefix.with_suffix('.json').read_bytes()
    data = json.loads(raw)
    with prefix.with_suffix('.csv').open(newline='') as handle:
        rows = list(csv.DictReader(handle))
    by_tick = {int(row['tick']): row for row in rows}
    assessment_path = Path(str(prefix) + '-cycle6.json')
    assessment = json.loads(assessment_path.read_text()) if assessment_path.exists() else None
    return {
        'label': label,
        'result_sha256': hashlib.sha256(raw).hexdigest(),
        'threads': data['threads'], 'substeps': data['substeps'],
        'completed_ticks': data['completed_ticks'], 'fault': data['fault'],
        'physics_ms': data['physics_ms'],
        'total_physics_ms': sum(float(row['physics_ms']) for row in rows),
        'total_narrowphase_ms': sum(float(row['narrowphase_ms']) for row in rows),
        'narrowphase_percent': data['narrowphase_percent'],
        'max_sat_m': max(float(row['oracle_max_overlap_m']) for row in rows),
        'max_floor_m': max(float(row['floor_intrusion_m']) for row in rows),
        'sleeping_at_5s': int(by_tick[300]['sleeping']) if 300 in by_tick else None,
        'sleeping_at_6s': int(by_tick[360]['sleeping']) if 360 in by_tick else None,
        'warm_hit_rate': data['contact_coherence']['warm_hit_rate'],
        'reset_exact': data['reset_exact'], 'reset_ms': data['reset_ms'],
        'replay_bit_identical': data['replay_bit_identical'],
        'replay_compared_ticks': data['replay_compared_ticks'],
        'initial_state_hash': data['initial_state_hash'],
        'peak_contacts': data['peak_contacts'],
        'peak_engine_memory_bytes': data['peak_engine_memory_bytes'],
        'peak_process_rss_bytes': data['peak_process_rss_bytes'],
        'performance_work': data.get('performance_work'),
        'provisional_correctness_pass': assessment['provisional_correctness_pass'] if assessment else None,
        'historical_strict_gate_pass': data['pass'],
        'cycle6_gate_pass': assessment['cycle6_gate_pass'] if assessment else None,
    }

labels = ['cycle5-attempt3-gate1', 'cycle6-profile-baseline', 'cycle6-attempt1-gate1']
labels += [f'cycle6-attempt2-t{n}' for n in (1, 2, 4, 8)]
labels += [f'cycle6-attempt3-t{n}' for n in (1, 8)]
runs = [read_run(label) for label in labels]
by_name = {run['label']: run for run in runs}
before = by_name['cycle6-profile-baseline']
accepted = by_name['cycle6-attempt2-t8']
profile = json.loads((REPORTS / 'cycle6-profile-summary.json').read_text())
summary = {
    'cycle': 6, 'authorized_candidates': 3, 'used_candidates': 3,
    'status': 'Four-substep regression floor passed; performance gate failed; two substeps rejected; engine changes stopped',
    'retained_engine_commit': '7c0a60e4c18e8c38d25c75f6fac8beb8d9594dfd',
    'single_thread_candidate_commit': 'ab92efcc82e9f94a2f2f0eda8104c02172846229',
    'two_substep_experiment_commit': '9b31c2810d7a2ffccf0a359a6069241abc04d9b4',
    'default_substeps': 4, 'default_total_threads': 1,
    'best_measured_accepted_configuration': {'substeps': 4, 'total_threads': 8},
    'thread_count_includes_caller': True, 'available_cpu_affinity': list(range(9)),
    'regression_contract': {'max_sat_m': .027, 'minimum_sleeping_at_5s': 210,
        'bodies': 216, 'complete_ticks': 360, 'exact_reset': True, 'within_and_cross_thread_hashes': 360},
    'maximum_tick_target_ms': 4.5,
    'best_accepted_maximum_over_target': accepted['physics_ms']['max'] / 4.5,
    'speedup_fresh_cycle5_to_best_accepted': {
        'median': before['physics_ms']['median'] / accepted['physics_ms']['median'],
        'p99': before['physics_ms']['p99'] / accepted['physics_ms']['p99'],
        'maximum': before['physics_ms']['max'] / accepted['physics_ms']['max'],
        'total_physics': before['total_physics_ms'] / accepted['total_physics_ms'],
        'total_narrowphase_and_equal_call_throughput': before['total_narrowphase_ms'] / accepted['total_narrowphase_ms'],
        'baseline_narrowphase_wall_us_per_call': profile['baseline_narrowphase_inclusive_us_per_dispatch'],
        'accepted_narrowphase_wall_us_per_call': accepted['performance_work']['inclusive_narrowphase_wall_per_call_us'],
    },
    'profiling_top_three_disjoint_narrowphase_regions': [
        x for x in profile['coarse_phase_instrumented'] if x['name'] in ('patch_walk', 'surface_walk', 'manifold_reduce')],
    'tests': {'cpp_component_executables': 24, 'cpp_passed': 24, 'assessment_python_tests': 10,
        'assessment_python_passed': 10, 'six_cube_column_pass': True,
        'four_substep_threads_tested': [1, 2, 4, 8], 'four_substep_cross_thread_matching_hashes_each': 360,
        'two_substep_threads_tested': [1, 8], 'two_substep_cross_thread_matching_hashes': 360},
    'runs': runs,
    'limits': [
        'Sequential single observations on a shared host; not repeated statistical confidence intervals or a guarantee for other machines.',
        'Independent SAT and floor observers run outside the physics timer; setup and reset are separate.',
        'Batch narrowphase wall per call measures throughput. Summed task elapsed times include scheduling and are not CPU time.',
        'Accounted memory includes named owned capacities and a history-workspace concurrency bound; OS stacks and other untracked temporaries remain outside it. RSS is separate.',
        'Two substeps changed the physical trajectory and failed correctness; its timings are not a qualifying speedup.',
        'Static peak reproduction omits historical cache, travel-expanded discovery margin and surrounding bodies; it is not a causal replay.',
        'Historical strict 25mm/all-body-sleep gate remains failed; the explicit user-authorized Cycle6 floor is recorded separately.',
    ],
}
output = REPORTS / 'cycle6-summary.json'
if output.exists():
    raise SystemExit('refusing to overwrite archived summary')
output.write_text(json.dumps(summary, indent=2) + '\n')
print(json.dumps({k: summary[k] for k in ('status', 'best_accepted_maximum_over_target', 'speedup_fresh_cycle5_to_best_accepted')}, indent=2))
