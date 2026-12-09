#!/usr/bin/env python3
"""Read-only invariant and feature-lineage audit of the frozen captured trace.

No engine execution: each actual reduction is checked against its recorded
input/output. Support-area choices are not reproduced by this analysis.
"""
import argparse
from collections import Counter, defaultdict
import hashlib
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DIAGONAL = 0.57735026918962576451
DIRECTIONS = [(1,0,0),(-1,0,0),(0,1,0),(0,-1,0),(0,0,1),(0,0,-1)] + [
    tuple(DIAGONAL*x for x in signs) for signs in (
        (1,1,1),(1,1,-1),(1,-1,1),(1,-1,-1),
        (-1,1,1),(-1,1,-1),(-1,-1,1),(-1,-1,-1))]
FOCUS = '16908512449229420895'
CORNER = '9223372036854776302'


def sha(path): return hashlib.sha256(Path(path).read_bytes()).hexdigest()
def normal_bucket(n):
    return max(range(14), key=lambda i: sum(x*y for x,y in zip(n,DIRECTIONS[i])))
def geometry(c):
    return (c['kind'],*c['local_a'],*c['local_b'],*c['normal_b_to_a'],c['separation_m'])
def category(c,margin=.025):
    return 0 if c['separation_m'] < 0 else (1 if c['separation_m'] <= margin else 2)
def depth_order(c): return (c['separation_m'],int(c['feature_id']))
def unique_rows(contacts):
    groups = defaultdict(list)
    for c in contacts: groups[geometry(c)].append(c)
    return [min(group,key=lambda c:int(c['feature_id'])) for group in groups.values()]
def input_rows(event):
    return event.get('original_pool',event.get('current_pool',event.get('original_pool_current',[])))
def selected_rows(event):
    return event.get('selected',[r['contact'] for r in event.get('selected_current',[])])


def main():
    p=argparse.ArgumentParser()
    p.add_argument('--trace',type=Path,default=ROOT/'reports/cycle3-final-contact-raw.jsonl')
    p.add_argument('--output',type=Path,default=ROOT/'reports/cycle3-final-contact-lineage.json')
    args=p.parse_args()
    if args.output.exists():raise RuntimeError('Refusing to overwrite evidence')
    events=[json.loads(line) for line in args.trace.read_text().splitlines()]
    reductions=[];lineage=[]
    for index,event in enumerate(events):
        queried=input_rows(event);selected=selected_rows(event)
        selected_ids={c['feature_id'] for c in selected}
        if event['event'] in ('discovery','refresh'):
            raw=[r['contact'] for r in queried]
            canonical=unique_rows(raw)
            candidates={geometry(c):c for c in canonical}
            selected_geometry={geometry(c) for c in selected}
            assert len(selected_geometry)==len(selected),('selected duplicate',index)
            assert selected_geometry<=candidates.keys(),('selected not in input',index)
            assert len(selected)<=8,('pair capacity',index)
            counts=Counter(normal_bucket(c['normal_b_to_a']) for c in selected)
            assert max(counts.values(),default=0)<=4,('bucket capacity',index)
            for c in selected:
                assert c['feature_id']==candidates[geometry(c)]['feature_id'],('alias owner',index)
            classes=Counter(category(c) for c in canonical)
            selected_classes=Counter(category(c) for c in selected)
            for lower in (1,2):
                if selected_classes[lower]:
                    assert all(geometry(c) in selected_geometry for c in canonical if category(c)<lower),('class priority',index)
            by_bucket=defaultdict(list)
            for c in canonical:
                if c['separation_m']<0:by_bucket[normal_bucket(c['normal_b_to_a'])].append(c)
            minima=[]
            for bucket,contacts in sorted(by_bucket.items()):
                deepest=min(contacts,key=depth_order)
                assert geometry(deepest) in selected_geometry,('bucket minimum',index,bucket)
                minima.append({'bucket':bucket,'feature_id':deepest['feature_id'],
                               'depth_m':-deepest['separation_m'],'unique_penetrating_rows':len(contacts)})
            if by_bucket:
                deepest=min(canonical,key=depth_order)
                assert geometry(deepest) in selected_geometry,('global minimum',index)
            reductions.append({'event_index':index,'event':event['event'],'tick':event['tick'],
                'substep':event['substep'],'iteration':event['iteration'],'phase':event['phase'],
                'raw_count':len(raw),'unique_count':len(canonical),'duplicates':len(raw)-len(canonical),
                'selected_count':len(selected),'class_counts':dict(classes),
                'selected_class_counts':dict(selected_classes),'negative_bucket_count':len(by_bucket),
                'negative_bucket_minima':minima,'all_invariants_pass':True})
        if event['tick']==131 and event['substep']==1:
            entry={'event_index':index,'event':event['event'],'phase':event['phase'],
                'iteration':event['iteration'],'sat_overlap_m':event['sat_overlap_m'],
                'changed_pair':event.get('changed_pair'),
                'changed_feature':event.get('changed_feature')}
            for name,feature in (('focus',FOCUS),('previous_minimum',CORNER)):
                found=[r for r in queried if r['contact']['feature_id']==feature]
                if found:
                    r=found[0]
                    entry[name]={'feature_id':feature,'selected':feature in selected_ids,
                        'source_local':r['source_local'],'distance_m':r['distance_m'],
                        'response_normal_local':r['response_normal_local'],
                        'field_value_m':r['field_value_m']}
            if index==82:
                canonical=sorted(unique_rows([r['contact'] for r in queried]),key=depth_order)
                entry['focus_unique_global_rank_1based']=next(i+1 for i,c in enumerate(canonical) if c['feature_id']==FOCUS)
                entry['selected_contacts']=selected
                entry['focus_same_bucket_order']=[{'feature_id':c['feature_id'],'distance_m':c['separation_m']}
                    for c in canonical if normal_bucket(c['normal_b_to_a'])==3]
            lineage.append(entry)
    queries=[r for event in events for key in ('original_pool','current_pool','original_pool_current','selected_current','fresh_raw') for r in event.get(key,[])]
    fresh_faults=[{'index':i,'fault':e['fresh_fault']} for i,e in enumerate(events) if e.get('fresh_fault')]
    query_faults=[r for r in queries if 'query_fault' in r or r.get('status')!=0]
    result={'diagnostic_only':True,'engine_executions':0,'support_area_reducer_reimplemented':False,
        'trace_sha256':sha(args.trace),'analyzer_sha256':sha(__file__),
        'actual_reductions_checked':len(reductions),'all_reduction_invariants_pass':True,
        'diagnostic_fresh_faults':fresh_faults,'diagnostic_query_fault_count':len(query_faults),
        'reductions':reductions,'focus_feature_id':FOCUS,'lineage':lineage}
    args.output.write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps({k:v for k,v in result.items() if k not in ('reductions','lineage')},indent=2))
    for e in lineage:
        print(e['event_index'],e['phase'],e['changed_pair'],
              'focus_mm=',round(-1000*e['focus']['distance_m'],9),
              'selected=',e['focus']['selected'])


if __name__=='__main__':main()
