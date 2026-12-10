"""Attribute the first changed benchmark state without editing either solver path."""
import csv
import json
from collections import Counter, defaultdict
from pathlib import Path
import sys

work, archived = map(Path, sys.argv[1:])
A, B = ("a","b")
epoch=lambda r:(int(r["tick"]),int(r["sub"]))
identity=lambda r:int(r["body"])
physical=("asleep","timer","x","y","z","qw","qx","qy","qz","vx","vy","vz","wx","wy","wz")
saved={A:"stock-t4",B:"on-t4"}
def read(path):
    with path.open(newline="") as f: return list(csv.DictReader(f))
def rows(mode,kind): return read(work/mode/(kind+".csv"))
def bench(mode):
    path=work/mode/"bench.json"
    return read(path.with_suffix(".csv")),json.loads(path.read_text())
def pool(r,T):
    return [x for x in r if epoch(x)==T]
def copied_marks(r):
    return [(int(x["id"]),int(x["old_id"]),int(x["miss"]),float(x["normal_warm"])) for x in r]
def floor_force(R):
    result={}
    for r in R:
        x,y,z,j,tx,ty,tz=(float(r[k]) for k in ("rx","ry","rz","normal_j","tx","ty","tz"))
        result[int(r["id"])]={
            "normal_j":j,"normal_torque_x":-z*j,"normal_torque_z":x*j,
            "total_torque_x":y*tz-z*(j+ty),"total_torque_z":x*(j+ty)-y*tx,
        }
    return result

one,two=bench(A),bench(B)
reference={}
for mode,(trace,j) in zip((A,B),(one,two)):
    prev=read(archived/("gate-"+saved[mode]+".csv"))
    assert len(prev)==len(trace)==360
    same = sum(x["tick"]==y["tick"] and x["state_hash"]==y["state_hash"] for x,y in zip(prev,trace))
    assert same==360 and j["reset_exact"] and j["replay_bit_identical"] and j["replay_compared_ticks"]==360
    reference[mode]={"archive_hashes_equal":same,"reset":True,"replay_ticks":j["replay_compared_ticks"]}
diverged=next(int(x["tick"]) for x,y in zip(one[0],two[0]) if x["state_hash"]!=y["state_hash"])
sel={m:rows(m,"selection") for m in (A,B)}
warm={m:rows(m,"warm") for m in (A,B)}
solved={m:rows(m,"solved") for m in (A,B)}
dynamic={m:rows(m,"dynamic") for m in (A,B)}
stage={m:{(epoch(r),r["phase"],identity(r)):r for r in rows(m,"boundary")} for m in (A,B)}
frames={m:{(int(r["tick"]),identity(r)):r for r in rows(m,"frames")} for m in (A,B)}
others=[r for r in sel[B] if r["changed"]=="1"]
first=min(epoch(r) for r in others)
assert first[0]==diverged
first_solve={
    ph:sorted(i for (t,p,i),r in stage[A].items()
              if t==first and p==ph and any(r[k]!=stage[B][(t,p,i)][k] for k in physical))
    for ph in ("pre","solved")
}
assert not first_solve["pre"]
candidates=sorted(identity(r) for r in pool(others,first))
selections={m:{identity(s):s for s in pool(sel[m],first)} for m in (A,B)}
watched={m:defaultdict(lambda:{"warm":[],"solved":[]}) for m in (A,B)}
for m in (A,B):
    for tag,csv_rows in (("warm",warm[m]),("solved",solved[m])):
        for row in pool(csv_rows,first): watched[m][identity(row)][tag].append(row)
control=min(i for i in selections[A].keys() & selections[B].keys()
            if i not in candidates and i not in first_solve["solved"] and
            any(float(row["normal_warm"])>0 for row in watched[A][i]["warm"]) and
            watched[A][i]==watched[B][i] and selections[A][i]==selections[B][i])
at_boundary={}
for i in candidates+[control]:
    a,b=(watched[m][i] for m in (A,B))
    aa,bb=(selections[m][i] for m in (A,B))
    assert aa["after_ids"]==bb["before_ids"]
    la={int(r["id"]):r for r in a["warm"]}
    lb={int(r["id"]):r for r in b["warm"]}
    at_boundary[i]={
        "stock_ids":aa["after_ids"],"candidate_ids":bb["after_ids"],
        "stock_area":float(aa["after_area"]),"candidate_area":float(bb["after_area"]),
        "stock_warm_rows":copied_marks(a["warm"]),"candidate_warm_rows":copied_marks(b["warm"]),
        "common_features_whose_warm_match_changed":sorted(k for k in la.keys()&lb.keys()
            if any(la[k][q]!=lb[k][q] for q in ("old_id","miss","normal_warm"))),
        "stock_impulses":floor_force(a["solved"]),"candidate_impulses":floor_force(b["solved"]),
    }
    for m in (A,B):
        pre=stage[m][(first,"pre",i)]
        after=stage[m][(first,"solved",i)]
        at_boundary[i][m+"_solved_omega"]=[float(after[k]) for k in ("wx","wy","wz")]
        at_boundary[i][m+"_positive_dynamic_neighbors"]=sorted(
            (int(r["a"]) if int(r["b"])==i else int(r["b"])) for r in pool(dynamic[m],first)
            if i in (int(r["a"]),int(r["b"])))
    at_boundary[i]["pre_omega"]=[float(pre[k]) for k in ("wx","wy","wz")]
    at_boundary[i]["total_floor_angular_impulse"] = {
        m:[sum(x[f"total_torque_{axis}"] for x in at_boundary[i][m+"_impulses"].values())
           for axis in ("x","z")] for m in ("stock","candidate")}
    at_boundary[i]["total_floor_normal_impulse"] = {
        m:sum(x["normal_j"] for x in at_boundary[i][m+"_impulses"].values()) for m in ("stock","candidate")}

end_results={}
ids=set(i for t,i in frames[A] if t==300)
assert len(ids)==216
change_time=defaultdict(set)
for r in others: change_time[epoch(r)].add(identity(r))
def reachability(modes):
    edges=defaultdict(list)
    for m in modes:
        for r in dynamic[m]:
            edges[epoch(r)].append((int(r["a"]),int(r["b"])))
    reached=set()
    for t in range(1,301):
        for s in range(4):
            at=(t,s)
            reached.update(change_time[at])
            links=edges[at]
            grow=True
            while grow:
                grow=False
                for x,y in links:
                    if (x in reached)!=(y in reached):
                        reached.update((x,y));grow=True
    return reached

reach={name:reachability(m) for name,m in (
    ("stock", (A,)), ("candidate", (B,)), ("union", (A,B)))}
first_direct={}
for event in sorted(change_time):
    for i in change_time[event]:
        first_direct.setdefault(i,event)
levels={i:next((t for t in range(1,361)
                if frames[A][t,i]!=frames[B][t,i]),361) for i in ids}
plane_queried=defaultdict(set)
for mode in (A,B):
    for r in sel[mode]:
        plane_queried[identity(r)].add(int(r["tick"]))
witness=[]
for r in dynamic[B]:
    t,s=epoch(r)
    for near,far in ((int(r["a"]),int(r["b"])),(int(r["b"]),int(r["a"]))):
        if near in first_direct and first_direct[near][0]<t and levels[near]<t==levels[far] and not any(
                q<=t for q in plane_queried[far]):
            witness.append((t,s,near,far,r))
assert witness
t,s,mover,receiver,pair=min(witness,key=lambda x:x[:4])
assert levels[receiver]==t
assert all(frames[A][earlier,receiver]==frames[B][earlier,receiver] for earlier in range(1,t))
old_pair=next(r for r in dynamic[A] if epoch(r)==(t,s) and r["a"]==pair["a"] and r["b"]==pair["b"])
spread_link={"tick":t,"substep":s,"direct_body":mover,"receiver":receiver,
             "direct_first_changed_boundary":first_direct[mover],
             "receiver_had_a_floor_query":False,
             "receiver_first_changed_tick":levels[receiver],
             "stock_native_positive_pair_impulse":float(old_pair["j"]),
             "candidate_native_positive_pair_impulse":float(pair["j"])}
for t in (86,120,180,240,300,360):
    a={i for i in ids if frames[A][t,i]["asleep"]=="1"}
    b={i for i in ids if frames[B][t,i]["asleep"]=="1"}
    slow=a-b
    end_results[t]={"stock_sleep":len(a),"candidate_sleep":len(b),
       "stock_only_ids":sorted(slow),"candidate_only_ids":sorted(b-a)}
    end_results[t]["stock_only_changed_directly_by_then"]=sum(
        i in first_direct and first_direct[i][0]<=t for i in slow)
    if t==300:
        end_results[t]["impulse_reachability"] = {
            k:{"whole_population":len(v),"stock_only":len(slow&v)} for k,v in reach.items()}

summary_windows={}
for start,stop in [(1,21),(22,60),(61,180),(181,300),(301,360),(1,360)]:
    low={}
    for m in (A,B):
        Q=[r for r in sel[m] if start<=epoch(r)[0]<=stop]
        W=[r for r in warm[m] if start<=epoch(r)[0]<=stop]
        ch=[r for r in Q if r["changed"]=="1"];D=[r for r in dynamic[m] if start<=epoch(r)[0]<=stop]
        hit=[r for r in W if r["old_id"]!="-1"]
        low[m]={
            "plane_queries":len(Q),"rule_applications":sum(r["applied"]=="1" for r in Q),
            "changed_queries":len(ch),"changed_bodies":len({identity(r) for r in ch}),
            "changed_row_counts":dict(Counter(r["before_n"]+"->"+r["after_n"] for r in ch)),
            "area_gain_change":sum(float(r["after_area"])-float(r["before_area"])>1e-14 for r in ch),
            "area_loss_change":sum(float(r["before_area"])-float(r["after_area"])>1e-14 for r in ch),
            "plane_rows":len(W),"warm_hits":len(hit),"same_feature_warm":sum(r["id"]==r["old_id"] for r in hit),
            "positive_warm_j":sum(float(r["normal_warm"])>0 for r in hit),
            "dynamic_positive_pair_substeps":len(D),
        }
    summary_windows[f"{start}-{stop}"]=low
result={"reference":reference,"first_hash_difference":diverged,"first_changed_substep":first,
        "first_changed_bodies":candidates,"physical_diff_on_first_input_and_after_solve":first_solve,
        "same_boundary_unchanged_control_body":control,"first_boundary":at_boundary,
        "first_link_to_a_receiver_without_a_floor_query":spread_link,
        "last_actual_rule_change":max(epoch(r) for r in others),
        "sleep_cohorts":end_results,"windows":summary_windows}
print(json.dumps(result,indent=2,allow_nan=False))
