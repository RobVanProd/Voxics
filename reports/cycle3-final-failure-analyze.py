#!/usr/bin/env python3
"""Summarize preserved partial replay and small repros; no physics runs."""
from pathlib import Path
import json, math

ROOT = Path(__file__).resolve().parents[1]
REPORTS = ROOT / 'reports'
def read(name):
    return json.loads((REPORTS / name).read_text())
def lines(name):
    result=[]
    for line in (REPORTS / name).read_text().splitlines():
        try:result.append(json.loads(line))
        except json.JSONDecodeError:break
    return result
def norm(v):
    return math.sqrt(sum(x*x for x in v))

history = lines('cycle3-final-failure-body185.jsonl')
assert [row['tick'] for row in history]==list(range(1,249))
small = read('cycle3-final-failure-small-repros.json')
production = read('cycle3-attempt3-gate1.json')
verification = {
    'diagnostic_only': True,
    'physics': '9fd6f79',
    'full_replay_runs_started': 1,
    'full_replay_runs_completed': 0,
    'process_lost_after_external_interruption': True,
    'full_replay_restarted': False,
    'persisted_verified_prefix_ticks': 248,
    'last_stdout_progress_tick': 240,
    'verification_basis': 'Each complete body185 history row is emitted only after exact archived state hash, SAT, ground minimum and escaped-center count checks pass.',
    'final_guard_observed_in_instrumented_full_run': False,
    'production_benchmark_completed_ticks': production['completed_ticks'],
    'production_benchmark_replay_compared_ticks': production['replay_compared_ticks'],
    'production_benchmark_fault': production['fault'],
    'covered_floor_peak_m_from_production': production['max_floor_penetration_m'],
    'covered_floor_peak_body': None,
    'covered_floor_peak_tick': None,
    'floor_attribution_unavailable_reason': 'Peak witness metadata remained in the lost process memory; the partial stdout confirms the same rounded peak by tick180.',
    'small_reproductions_completed': True,
}
(REPORTS/'cycle3-final-failure-verification.json').write_text(json.dumps(verification,indent=2)+'\n')
by_tick = {row['tick']: row for row in history}
contact_rows = [row for row in history if row['neighbors']]
last_contact = contact_rows[-1] if contact_rows else None
tail = []
for row in reversed(history):
    if norm(row['freefall_velocity_residual']) > 1e-12 or row['neighbors']:
        break
    tail.append(row)
tail.reverse()
guard = small['guard_continuation']
linear,angular,gravity = (guard[k] for k in ('linear_ratio','angular_ratio','gravity_ratio'))
def first_ground_flag(key):
    return next((row['tick'] for row in history if row['ground'][key]), None)
first_whole = first_ground_flag('whole_projected_bounds_outside')
first_center = first_ground_flag('center_outside')
first_corner = first_ground_flag('any_corner_outside')
non_gravity = [row for row in history if norm(row['freefall_velocity_residual'])>1e-12]

result = {
    'diagnostic_only': True,
    'frozen_physics': '9fd6f79',
    'verification': verification,
    'body185': {
        'last_contact_link_tick': last_contact['tick'] if last_contact else None,
        'last_contact_link_state': last_contact,
        'first_any_corner_escape': by_tick.get(first_corner),
        'first_center_escape': by_tick.get(first_center),
        'first_whole_projected_bounds_escape': by_tick.get(first_whole),
        'continuous_zero_contact_freefall_tail_first_tick': tail[0]['tick'] if tail else None,
        'freefall_tail_frames': len(tail),
        'tail_max_gravity_only_velocity_residual_mps': max((norm(row['freefall_velocity_residual']) for row in tail), default=None),
        'last_non_gravity_linear_velocity_change_tick': non_gravity[-1]['tick'] if non_gravity else None,
        'angular_velocity_note': 'Spin changes during torque-free integration because the engine preserves world angular momentum while rotating the local inertia.',
        'max_observed_linear_speed_mps_through248': max(norm(row['body']['linear']) for row in history),
        'max_observed_angular_speed_radps_through248': max(norm(row['body']['angular']) for row in history),
        'guard_single_body_continuation': guard,
        'guard_ratio_components_voxels': {'linear': linear, 'angular': angular, 'gravity_allowance': gravity, 'sum': linear+angular+gravity},
        'guard_is_predicted_pre_discovery': True,
        'last_persisted_full_world_state': history[-1],
    },
    'small_reproductions': small['cold_cases'],
    'static_pair131': small['static_pair131'],
    'cold_two_or_four_body_dynamic_worst_overlap_reproduced': False,
    'warm_cache_and_missing_body102_influence_resolved': False,
}
(REPORTS / 'cycle3-final-failure-analysis.json').write_text(json.dumps(result, indent=2)+'\n')
print(json.dumps({
    'verified_diagnostic_prefix': verification['persisted_verified_prefix_ticks'],
    'floor_peak': {'tick': None, 'body': None, 'm': verification['covered_floor_peak_m_from_production']},
    'body185_last_contact': result['body185']['last_contact_link_tick'],
    'body185_escape_ticks': [first_corner, first_center, first_whole],
    'body185_freefall_tail_first': result['body185']['continuous_zero_contact_freefall_tail_first_tick'],
    'body185_guard_components': result['body185']['guard_ratio_components_voxels'],
    'cases': result['small_reproductions'],
}, indent=2))
