#!/usr/bin/env python3
"""Derive static support/coherence evidence; never execute a physics variant."""
import collections
import itertools
import json
import math
from pathlib import Path
import statistics

root = Path(__file__).resolve().parent
rows = [json.loads(line) for line in (root / 'cycle5-attempt2-manifold-observer.jsonl').open()]
rows = [row for row in rows if row['tick'] >= 60]

def stats(values):
    return dict(min=min(values), median=statistics.median(values), max=max(values))

def near(match):
    return match is not None and match['distance'] <= .005

def polygon_area(points):
    return abs(sum(a[0]*b[1] - a[1]*b[0]
                   for a, b in zip(points, points[1:]+points[:1]))) * .5

def maximum_subset(hull, count, mandatory=None):
    # Geometric existence/coverage comparison only; no row set goes to a solver.
    if count >= len(hull):
        return polygon_area(hull), list(range(len(hull)))
    choices = (i for i in range(len(hull)) if i != mandatory)
    best_area, best_indices = -1, []
    for indices in itertools.combinations(choices, count - (mandatory is not None)):
        ordered = sorted(indices + (() if mandatory is None else (mandatory,)))
        area = polygon_area([hull[i] for i in ordered])
        if area > best_area:
            best_area, best_indices = area, ordered
    return best_area, best_indices

cases = []
lost = []
for row in rows:
    assert len(row['groups']) == 1
    group = row['groups'][0]
    assert group['bucket'] == 3 and group['eligible_class'] == 0
    hull = [p['plane'] for p in group['raw_hull']]
    deepest = group['deepest']
    dp = group['deepest_plane']
    di = min(range(len(hull)), key=lambda i:math.dist(dp, hull[i]))
    assert math.dist(dp, hull[di]) < 1e-9
    best4, indices4 = maximum_subset(hull, 4)
    best4d, indices4d = maximum_subset(hull, 4, di)
    best5d, indices5d = maximum_subset(hull, 5, di)
    old_deep = row['previous_selected_matches'][0]
    old_raw = old_deep['same_id_raw']
    current_cold = [m for m in row['current_selected_matches'] if not near(m['previous'])]
    lost_here = [m for m in row['previous_selected_matches'] if near(m['raw']) and not near(m['selected'])]
    case = {
        'tick':row['tick'], 'a':row['a'], 'b':row['b'],
        'raw_hull_vertices':len(hull), 'raw_area_m2':group['raw_hull_area'],
        'retained_area_m2':group['selected_hull_area'],
        'retained_area_fraction':group['selected_hull_area']/group['raw_hull_area'],
        'max_4_hull_area_m2':best4, 'max_4_with_deepest_area_m2':best4d,
        'max_5_with_deepest_area_m2':best5d,
        'retained_fraction_of_max_4_with_deepest':group['selected_hull_area']/best4d,
        'max_5_with_deepest_fraction':best5d/group['raw_hull_area'],
        'deepest_constraint_area_cost_m2':best4-best4d,
        'extra_row_area_gain_m2':best5d-best4d,
        'deepest_id':deepest['id'], 'old_deepest_id':old_deep['old']['id'],
        'deepest_id_changed':deepest['id']!=old_deep['old']['id'],
        'old_deepest_raw_distance_m':None if old_raw is None else old_raw['distance'],
        'old_deepest_depth_gap_m':None if old_raw is None else old_raw['row']['separation']-deepest['separation'],
        'current_rows_without_near_previous':len(current_cold),
        'old_rows_raw_available_but_not_selected':len(lost_here),
        'best_4_hull_indices':indices4, 'best_4_with_deepest_hull_indices':indices4d,
        'best_5_with_deepest_hull_indices':indices5d,
    }
    cases.append(case)
    for match in lost_here:
        lost.append({'tick':row['tick'],'a':row['a'],'b':row['b'],**match})

change = [c for c in cases if c['deepest_id_changed']]
summary = {
    'scope':'Fresh static geometry at saved outer-tick poses, ticks60-170 inclusive, adjacent dynamic pairs1/2 through5/6. No World::step, altered reducer, or alternative physical candidate. 5mm independent-nearest anchor comparisons do not emulate one-to-one substep cache assignment.',
    'hull_contract':'Convex hull of admitted penetrating raw points in the deepest normal tangent plane, using body A world anchors. The observer drops numerical collinear hull vertices at 1e-14 m^2. This has no effect on source candidates or mandatory depths.',
    'geometric_subset_contract':'Maximum areas are finite enumeration of already admitted raw-hull vertices. They are geometric capacity comparisons, not proposed dynamic solver results. No contacts are invented or enlarged.',
    'pair_pose_count':len(rows), 'all_bucket':3,
    'all_selected_count':4,
    'all_deepest_retained':all(g['deepest_preserved'] for r in rows for g in r['groups']),
    'deepest_interior_raw_hull_count':sum(g['deepest_hull_edge_distance']>1e-9 for r in rows for g in r['groups']),
    'retained_raw_hull_area_fraction':stats([c['retained_area_fraction'] for c in cases]),
    'retained_fraction_of_max_4_with_deepest':stats([c['retained_fraction_of_max_4_with_deepest'] for c in cases]),
    'max_5_with_deepest_raw_area_fraction':stats([c['max_5_with_deepest_fraction'] for c in cases]),
    'deepest_constraint_area_cost_m2':stats([c['deepest_constraint_area_cost_m2'] for c in cases]),
    'extra_row_area_gain_m2':stats([c['extra_row_area_gain_m2'] for c in cases]),
    'retained_area_below_90pct_count':sum(c['retained_area_fraction']<.9 for c in cases),
    'old_selected_rows':sum(len(r['previous_selected_matches']) for r in rows),
    'old_selected_raw_available':sum(near(m['raw']) for r in rows for m in r['previous_selected_matches']),
    'old_selected_raw_available_but_lost':len(lost),
    'old_selected_not_raw_available':sum(not near(m['raw']) for r in rows for m in r['previous_selected_matches']),
    'current_rows_without_near_previous':sum(c['current_rows_without_near_previous'] for c in cases),
    'deepest_id_changed_count':len(change),
    'current_cold_rows_on_deepest_change':sum(c['current_rows_without_near_previous'] for c in change),
    'current_cold_rows_without_deepest_change':sum(c['current_rows_without_near_previous'] for c in cases if not c['deepest_id_changed']),
    'deepest_changed_winning_depth_gap_m':stats([c['old_deepest_depth_gap_m'] for c in change if c['old_deepest_depth_gap_m'] is not None]),
    'lost_old_raw_anchor_distance_m':stats([m['raw']['distance'] for m in lost]),
    'lost_old_nearest_selected_anchor_distance_m':stats([m['selected']['distance'] for m in lost if m['selected']]),
    'examples':[c for c in cases if (c['tick'],c['a']) in [(77,2),(128,5),(129,5),(130,5),(120,1)]],
}
hull_hints = {name:{'raw_available':0,'hull_available':0} for name in
              ['all_old_rows','lost_old_rows','lost_nonmandatory_old_rows']}
excluded = []
for row in rows:
    vertices = [p['row'] for p in row['groups'][0]['raw_hull']]
    for index, match in enumerate(row['previous_selected_matches']):
        if not near(match['raw']):
            continue
        old = match['old']
        available = any(sum(a*b for a,b in zip(old['normal'],v['normal']))>.98
                        and max(math.dist(old['a'],v['a']),math.dist(old['b'],v['b']))<=.005
                        for v in vertices)
        categories = ['all_old_rows']
        is_lost = not near(match['selected'])
        if is_lost:
            categories += ['lost_old_rows']
            if index != 0:
                categories += ['lost_nonmandatory_old_rows']
            if not available:
                excluded.append({'tick':row['tick'],'a':row['a'],'b':row['b'],
                                 'old_index':index,'old_feature':old['id']})
        for name in categories:
            hull_hints[name]['raw_available'] += 1
            hull_hints[name]['hull_available'] += available
summary['strict_current_hull_hint_availability'] = hull_hints
summary['lost_raw_available_rows_without_hull_correspondence'] = excluded
(root/'cycle5-attempt2-manifold-analysis.json').write_text(json.dumps(summary,indent=2)+'\n')
(root/'cycle5-attempt2-manifold-cases.json').write_text(json.dumps(cases,indent=2)+'\n')
(root/'cycle5-attempt2-manifold-lost-rows.json').write_text(json.dumps(lost,indent=2)+'\n')
print(json.dumps({k:v for k,v in summary.items() if k not in ['examples']},indent=2))
