#!/usr/bin/env python3
"""Summarize frozen final-attempt contact-pool observations without simulation."""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import sys

ROOT=Path(__file__).resolve().parents[1]


def sha(path): return hashlib.sha256(Path(path).read_bytes()).hexdigest()
def valid(rows): return [r for r in rows if r.get('status')==0 and isinstance(r.get('distance_m'),(int,float))]
def best(rows,key='distance_m'):
    rows=valid(rows)
    return min(rows,key=lambda r:(r[key],int(r['contact']['feature_id']))) if rows else None
def depth(rows):
    row=best(rows)
    return max(0.0,-row['distance_m']) if row else 0.0
def selected_depth(rows): return max([0.0]+[-r['separation_m'] for r in rows])
def describe(row):
    if row is None:return None
    fields=('source_local','target_query_local','distance_m','field_value_m','field_gradient',
            'response_normal_local','in_original_pool_identity','in_original_pool_source_point',
            'nearest_pool_source_distance_m','nearest_pool_feature_id')
    return {'feature_id':row['contact']['feature_id'],'stored_separation_m':row['contact']['separation_m'],
            'optimized':bool(int(row['contact']['feature_id'])&(1<<62)),
            **{k:row[k] for k in fields if k in row}}


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--trace',type=Path,required=True)
    parser.add_argument('--output',type=Path,default=ROOT/'reports/cycle3-final-contact-analysis.json')
    args=parser.parse_args()
    if args.output.exists():raise RuntimeError('Refusing to overwrite evidence')
    events=[json.loads(line) for line in args.trace.read_text().splitlines()]
    summaries=[];stage_deltas=[];previous=None
    for index,row in enumerate(events):
        summary={key:row[key] for key in ('event','tick','substep','iteration','phase','sat_overlap_m')}
        summary['event_index']=index
        summary['sat_voxel_a']=row['sat_voxel_a'];summary['sat_voxel_b']=row['sat_voxel_b']
        if row['event']=='discovery':
            pool=row['original_pool']
            summary.update(original_count=len(pool),base_margin_m=row['base_margin_m'],
                           full_margin_m=row['full_margin_m'],pool_depth_m=depth(pool),
                           selected_count=len(row['selected']),selected_depth_m=selected_depth(row['selected']),
                           deepest_original=describe(best(pool)))
        elif row['event']=='refresh':
            pool=row['current_pool']
            summary.update(original_count=row['original_count'],current_count=len(pool),
                           pass_number=row['pass'],final=row['final'],pool_depth_m=depth(pool),
                           selected_count=len(row['selected']),selected_depth_m=selected_depth(row['selected']),
                           deepest_current=describe(best(pool)))
        else:
            fresh=row['fresh_raw'];pool=row['original_pool_current'];selected=row['selected_current']
            summary.update(original_count=row['original_count'],pool_tick=row['pool_tick'],
                           pool_substep=row['pool_substep'],pool_depth_m=depth(pool),
                           selected_count=len(selected),selected_depth_m=depth(selected),
                           fresh_count=len(fresh),fresh_depth_m=depth(fresh),
                           fresh_reduced_depth_m=selected_depth(row['fresh_selected']),
                           fresh_fault=row['fresh_fault'],deepest_pool=describe(best(pool)),
                           deepest_selected=describe(best(selected)),deepest_fresh=describe(best(fresh)),
                           raw_field_minimum=describe(best(fresh,'field_value_m')),
                           changed_pair=row['changed_pair'],changed_feature=row['changed_feature'])
            negative=[r for r in valid(fresh) if r['distance_m']<0]
            over=[r for r in negative if r['distance_m']<-.025]
            def geometrically_covered(candidate):
                distance=candidate.get('nearest_pool_source_distance_m','Infinity')
                scale=max(1.0,*(abs(x) for x in candidate['source_local']))
                return isinstance(distance,(int,float)) and distance<=256*sys.float_info.epsilon*scale
            summary['fresh_negative_count']=len(negative)
            summary['fresh_negative_identity_covered']=sum(r['in_original_pool_identity'] for r in negative)
            summary['fresh_negative_roundoff_point_covered']=sum(geometrically_covered(r) for r in negative)
            summary['fresh_over_25mm_count']=len(over)
            summary['fresh_over_25mm_roundoff_point_covered']=sum(geometrically_covered(r) for r in over)
            summary['fresh_over_25mm_witnesses']=[describe(r) for r in over]
            if previous is not None:
                stage_deltas.append({'event_index':index,'tick':row['tick'],'substep':row['substep'],
                    'iteration':row['iteration'],'phase':row['phase'],
                    'changed_pair':row['changed_pair'],'changed_feature':row['changed_feature'],
                    'previous_event_index':previous['event_index'],
                    'sat_delta_m':row['sat_overlap_m']-previous['sat_overlap_m'],
                    'pool_depth_delta_m':summary['pool_depth_m']-previous['pool_depth_m'],
                    'fresh_depth_delta_m':summary['fresh_depth_m']-previous['fresh_depth_m'],
                    'selected_depth_delta_m':summary['selected_depth_m']-previous['selected_depth_m']})
            previous=summary
        summaries.append(summary)
    result={'diagnostic_only':True,'physical_method_changed':False,'world_runs':0,
            'trace_sha256':sha(args.trace),'analyzer_sha256':sha(__file__),
            'event_counts':dict(Counter(r['event'] for r in events)),
            'events':summaries,'stage_deltas':stage_deltas}
    args.output.write_text(json.dumps(result,indent=2)+'\n')
    for r in summaries:
        if r['event']!='stage' or r.get('changed_feature')=='0':
            keys=('event_index','event','tick','substep','iteration','phase','sat_overlap_m',
                  'original_count','current_count','pool_depth_m','selected_count','selected_depth_m',
                  'fresh_count','fresh_depth_m','fresh_over_25mm_count',
                  'fresh_over_25mm_roundoff_point_covered')
            print(json.dumps({k:r[k] for k in keys if k in r}))


if __name__=='__main__':main()
