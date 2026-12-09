#!/usr/bin/env python3
"""Independent occupancy-face audit of frozen Attempt 1 raw contact traces.

This reads serialized data only. Exposed rectangles, nearest-boundary distances,
normal cones, and duplicate comparisons never participate in engine response.
"""
import argparse
from collections import Counter, defaultdict
import hashlib
import itertools
import json
import math
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
AXES = [(1,0,0),(-1,0,0),(0,1,0),(0,-1,0),(0,0,1),(0,0,-1)]
C = 0.57735026918962576451
BUCKETS = AXES + [(C,C,C),(C,C,-C),(C,-C,C),(C,-C,-C),
                  (-C,C,C),(-C,C,-C),(-C,-C,C),(-C,-C,-C)]


def add(a,b): return [x+y for x,y in zip(a,b)]
def sub(a,b): return [x-y for x,y in zip(a,b)]
def mul(a,s): return [x*s for x in a]
def dot(a,b): return sum(x*y for x,y in zip(a,b))
def norm(a): return math.sqrt(dot(a,a))
def cross(a,b): return [a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0]]
def rotate(q,v):
    t = mul(cross(q[1:],v),2.0)
    return add(v,add(mul(t,q[0]),cross(q[1:],t)))
def inverse_rotate(q,v): return rotate([q[0],-q[1],-q[2],-q[3]],v)
def bucket(n): return max(range(14), key=lambda i: dot(n,BUCKETS[i]))
def angle(a,b):
    divisor = norm(a)*norm(b)
    return math.degrees(math.acos(max(-1.0,min(1.0,dot(a,b)/divisor)))) if divisor else None
def sha(path): return hashlib.sha256(Path(path).read_bytes()).hexdigest()


class Geometry:
    def __init__(self, record):
        self.h = record['voxel_size']
        self.dimensions = record['dimensions']
        self.occupied = {tuple(v) for v in record['occupied_voxels']}
        self.faces = []
        for voxel in sorted(self.occupied):
            for direction, normal in enumerate(AXES):
                neighbor = tuple(int(x+y) for x,y in zip(voxel,normal))
                if neighbor in self.occupied:
                    continue
                axis = direction//2
                low = [x*self.h for x in voxel]
                high = [(x+1)*self.h for x in voxel]
                coordinate = (voxel[axis]+(1 if direction%2==0 else 0))*self.h
                low[axis] = high[axis] = coordinate
                self.faces.append({'voxel':list(voxel),'direction':direction,'normal':normal,
                                   'low':low,'high':high})

    def tolerance(self,p):
        return 256*sys.float_info.epsilon*max(1.0,*(abs(x) for x in p),
                                              *(self.h*x for x in self.dimensions))

    def nearest(self,p):
        candidates = []
        for face in self.faces:
            point = [max(lo,min(hi,x)) for x,lo,hi in zip(p,face['low'],face['high'])]
            candidates.append((norm(sub(point,p)),face,point))
        distance = min(item[0] for item in candidates)
        eps = self.tolerance(p)
        nearest = [{'voxel':f['voxel'],'direction':f['direction'],'normal':f['normal'],
                    'point':point} for d,f,point in candidates if abs(d-distance)<=eps]
        return distance, nearest

    def incident(self,p):
        eps = self.tolerance(p)
        return [f for f in self.faces
                if all(lo-eps<=x<=hi+eps for x,lo,hi in zip(p,f['low'],f['high']))]

    def mask(self,p):
        mask = 0
        for f in self.incident(p): mask |= 1<<f['direction']
        return mask

    def location(self,p,boundary_distance):
        eps = self.tolerance(p)
        if boundary_distance<=eps:
            return 'boundary'
        cells = []
        for coordinate in p:
            u = coordinate/self.h
            values = {math.floor(u)}
            if abs(u-round(u))*self.h<=eps:
                values.add(round(u)-1)
                values.add(round(u))
            cells.append(values)
        return 'inside' if any(tuple(cell) in self.occupied for cell in itertools.product(*cells)) else 'outside'

    def stationarity(self,p,gradient):
        derivatives = []
        eps = self.tolerance(p)
        for face in self.incident(p):
            normal_axis = face['direction']//2
            for axis in range(3):
                if axis==normal_axis: continue
                if p[axis]>face['low'][axis]+eps:
                    derivatives.append((-gradient[axis],axis,-1,face))
                if p[axis]<face['high'][axis]-eps:
                    derivatives.append((gradient[axis],axis,1,face))
        if not derivatives:
            return {'has_incident_surface':False,'stationary_by_recorded_gradient':None}
        minimum = min(derivatives,key=lambda d:d[0])
        derivative_eps = 256*sys.float_info.epsilon*max(1.0,norm(gradient))
        return {'has_incident_surface':True,
                'stationary_by_recorded_gradient':minimum[0]>=-derivative_eps,
                'minimum_feasible_directional_derivative':minimum[0],
                'descent_axis':minimum[1], 'descent_sign':minimum[2],
                'descent_face_voxel':minimum[3]['voxel'],
                'descent_face_direction':minimum[3]['direction'],
                'derivative_roundoff_tolerance':derivative_eps}


def cone(direction, mask):
    projected = [x if mask&(1<<(2*i+(0 if x>=0 else 1))) else 0.0
                 for i,x in enumerate(direction)]
    squared = dot(direction,direction)
    fraction = dot(projected,projected)/squared if squared else 0.0
    deviation = math.degrees(math.acos(math.sqrt(max(0.0,min(1.0,fraction)))))
    return {'incident_mask':mask,'projection_fraction_squared':fraction,
            'deviation_deg_0_to_90':deviation,
            'compatible_at_existing_5deg':fraction>=math.cos(math.radians(5.0))**2}


def audit_candidate(record, begin, geometries):
    reverse = record['reverse']
    source_id = begin['body_b'] if reverse else begin['body_a']
    target_id = begin['body_a'] if reverse else begin['body_b']
    source = geometries[str(source_id)]
    target = geometries[str(target_id)]
    source_view = begin['b'] if reverse else begin['a']
    target_view = begin['a'] if reverse else begin['b']
    p = record['target_query_local']
    anchor = record['contact']['local_a' if reverse else 'local_b']
    source_point = record['source_local']
    distance, nearest = target.nearest(p)
    exit_distance, exit_nearest = target.nearest(anchor)
    exact_source_mask = source.mask(source_point)
    exact_exit_mask = target.mask(anchor)
    normal = record['projected']['normal_local']
    gradient_source = inverse_rotate(source_view['orientation_wxyz'],
                     rotate(target_view['orientation_wxyz'],record['raw']['field_gradient']))
    true_face_buckets = set()
    true_face_world = []
    for face in target.incident(anchor):
        world = rotate(target_view['orientation_wxyz'],face['normal'])
        if reverse: world=mul(world,-1)
        true_face_buckets.add(bucket(world))
        true_face_world.append({'direction':face['direction'],'world_b_to_a':world,
                                'bucket':bucket(world),
                                'ray_deviation_deg':angle(normal,face['normal'])})
    result = {
        'index':record['index'],'feature_id':record['contact']['feature_id'],
        'bucket':record['contact']['bucket'],'separation_m':record['contact']['separation_m'],
        'reverse':reverse,'source_body':source_id,'target_body':target_id,
        'source_is_corner':record['source_is_corner'],
        'optimized_witness':bool(int(record['source_sample_feature_id'])&(1<<62)),
        'source_local':source_point,'target_query_local':p,'target_anchor_local':anchor,
        'normal_b_to_a':record['contact']['normal_b_to_a'],
        'normal_target_local':normal,
        'target_geometric_location':target.location(p,distance),
        'exact_nearest_boundary_distance_m':distance,
        'exact_nearest_faces':nearest,
        'projected_exit_boundary_distance_m':exit_distance,
        'projected_exit_nearest_faces':exit_nearest,
        'source_mask_matches_actual_incident_faces':record['source_incident_normal_mask']==exact_source_mask,
        'recorded_source_cone':cone(record['required_source_outward_local'],record['source_incident_normal_mask']),
        'exact_source_cone':cone(record['required_source_outward_local'],exact_source_mask),
        'target_exit_cone':cone(normal,exact_exit_mask),
        'source_stationarity':source.stationarity(source_point,gradient_source),
        'actual_exit_face_buckets':sorted(true_face_buckets),
        'actual_exit_face_normals':true_face_world,
        'raw_field_value_m':record['raw']['field_value_m'],
        'raw_field_gradient':record['raw']['field_gradient'],
        'raw_boundary_normal':record['raw']['boundary_normal'],
        'projection_probes':record['projected']['projection_probes'],
    }
    if distance>target.tolerance(p):
        result['ray_length_over_exact_nearest_distance'] = abs(record['contact']['separation_m'])/distance
    return result


def geometric_tuple(record):
    c=record['contact']
    return tuple(c['local_a']+c['local_b']+c['normal_b_to_a']+[c['separation_m']])


def duplicate_audit(candidates,retained):
    penetrating=[c for c in candidates if c['contact']['separation_m']<0]
    exact=defaultdict(list)
    for c in penetrating: exact[geometric_tuple(c)].append(c)
    groups=[]
    epsilon=256*sys.float_info.epsilon
    for c in penetrating:
        values=geometric_tuple(c)
        for group in groups:
            other=geometric_tuple(group[0])
            if all(abs(x-y)<=epsilon*max(1.0,abs(x),abs(y)) for x,y in zip(values,other)):
                group.append(c)
                break
        else: groups.append([c])
    kept_ids={c['feature_id'] for c in retained}
    def describe(group):
        return {'indices':[c['index'] for c in group],
                'feature_ids':[c['contact']['feature_id'] for c in group],
                'source_is_corner':[c['source_is_corner'] for c in group],
                'optimized_witness':[bool(int(c['source_sample_feature_id'])&(1<<62)) for c in group],
                'represented_by_retained_id':any(c['contact']['feature_id'] in kept_ids for c in group)}
    unique_misses=[describe(group) for group in groups if not any(c['contact']['feature_id'] in kept_ids for c in group)]
    return {'raw_penetrating_count':len(penetrating),'exact_geometric_group_count':len(exact),
            'roundoff_geometric_group_count':len(groups),
            'componentwise_roundoff_factor':256,
            'exact_duplicate_groups':[describe(v) for v in exact.values() if len(v)>1],
            'roundoff_duplicate_groups':[describe(v) for v in groups if len(v)>1],
            'unrepresented_roundoff_groups_count':len(unique_misses),
            'unrepresented_roundoff_groups':unique_misses,
            'all_independent_penetrations_represented':bool(penetrating) and not unique_misses,
            'retained_penetrating_rows':sum(c['separation_m']<0 for c in retained),
            'raw_nonpenetrating_count':len(candidates)-len(penetrating),
            'retained_nonpenetrating_rows':sum(c['separation_m']>=0 for c in retained)}


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--raw',type=Path,required=True)
    parser.add_argument('--maps',type=Path,required=True)
    parser.add_argument('--output',type=Path,default=ROOT/'reports/cycle3-attempt1-overflow-analysis.json')
    args=parser.parse_args()
    if args.output.exists(): raise RuntimeError('Refusing to overwrite analysis')
    maps=json.loads(args.maps.read_text())
    geometries={key:Geometry(value) for key,value in maps.items()}
    calls={}
    for line in args.raw.read_text().splitlines():
        row=json.loads(line)
        event=row['event']
        if event=='begin': calls[row['call_id']]={'begin':row,'candidates':[]}
        elif event=='candidate': calls[row['call_id']]['candidates'].append(row)
        elif event=='reduction': calls[row['call_id']]['reduction']=row
        elif event=='retained': calls[row['call_id']]['retained']=row['contacts']
    output={'diagnostic_only':True,'physical_method_changed':False,'world_runs':0,
            'raw_sha256':sha(args.raw),'maps_sha256':sha(args.maps),
            'analysis_script_sha256':sha(__file__),'calls':[]}
    for call in calls.values():
        begin=call['begin']; candidates=call['candidates']; reduction=call.get('reduction')
        if reduction:
            assert len(candidates)==reduction['candidate_count']
            assert [c['index'] for c in candidates]==list(range(len(candidates)))
        summary={key:begin[key] for key in ('call_id','tick','substep','body_a','body_b','real_discovery','phase','margin_m','priority_margin_m')}
        summary['candidate_count']=len(candidates)
        summary['class_counts']=[sum(c['contact']['separation_m']<0 for c in candidates),
            sum(0<=c['contact']['separation_m']<=begin['priority_margin_m'] for c in candidates),
            sum(c['contact']['separation_m']>begin['priority_margin_m'] for c in candidates)]
        summary['buckets']=reduction['buckets'] if reduction else []
        summary['penetrating_buckets']=reduction['penetrating_buckets'] if reduction else 0
        summary['retained']=call.get('retained',[])
        summary['duplicates']=duplicate_audit(candidates,call.get('retained',[]))
        # Geometry checks cover every negative candidate at every logged pose.
        audits=[audit_candidate(c,begin,geometries) for c in candidates if c['contact']['separation_m']<0]
        summary['penetrating_candidate_geometry']=audits
        by_index={c['index']:c for c in audits}
        summary['bucket_minima_geometry']=[by_index[b['deepest_penetrating_index']]
            for b in summary['buckets'] if 'deepest_penetrating_index' in b]
        summary['negative_geometry_counts']={
            'locations':dict(Counter(c['target_geometric_location'] for c in audits)),
            'source_cone_incompatible_5deg':sum(not c['exact_source_cone']['compatible_at_existing_5deg'] for c in audits),
            'target_exit_cone_incompatible_5deg':sum(not c['target_exit_cone']['compatible_at_existing_5deg'] for c in audits),
            'recorded_source_mask_disagrees':sum(not c['source_mask_matches_actual_incident_faces'] for c in audits),
            'source_nonstationary_by_recorded_gradient':sum(c['source_stationarity']['stationary_by_recorded_gradient'] is False for c in audits),
            'actual_exit_face_buckets':sorted({b for c in audits for b in c['actual_exit_face_buckets']})}
        output['calls'].append(summary)
    args.output.write_text(json.dumps(output,indent=2)+'\n')
    for call in output['calls']:
        if call['real_discovery'] and call['tick']>=27:
            print(json.dumps({key:call[key] for key in ('call_id','tick','substep','body_a','body_b','candidate_count','class_counts','penetrating_buckets','negative_geometry_counts')}))
    print('Static geometry analysis complete; zero engine queries or World steps.')


if __name__=='__main__': main()
