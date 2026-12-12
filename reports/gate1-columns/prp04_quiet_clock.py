"""Offline only. Reconstruct elapsed time on the observed i5 trajectory.
No step, sleep mutation, threshold change, proposal or counterfactual state."""
from argparse import ArgumentParser
from fractions import Fraction
import json
import math
from pathlib import Path
from fixed_runs import require,ROOT,sha
from prp04_origin_report import one,reason

def inspect(d):
    path=ROOT/'include/voxics/world.hpp'
    header=path.read_text()
    require("double fixed_dt{1.0 / 60.0};" in header and "double sleep_quiet_time{0.4};" in header,
            "nominal clock changed")
    r,_,_,events,awake,quiet,meta=one(d,'i5','cov')
    require(not r['physical'] and r['sleeping']==[301,215,216] and awake[300]==[213] and
            not awake[301],"case changed")
    rows={t:quiet[t][213]for t in range(276,302)}
    require(bool(reason(rows[276])) and all(not reason(rows[t]) and rows[t][0]==213
            for t in range(277,302)),"quiet sequence or group changed")
    dt=1./60.
    limit=.4
    total=0.
    trace=[]
    for tick in range(277,302):
        n=tick-276
        q=rows[tick]
        require(total==q[1],"accumulation changed")
        total+=dt
        require((total>=limit)==(213 not in awake[tick]),"observed comparison")
        trace.append(dict(tick=tick,n=n,quiet=bool(q[2]),before_s=q[1],speed_m_s=q[3],
                 omega_rad_s=q[4],after_repeated_add_s=total,hex=total.hex(),asleep=213 not in awake[tick],
                 nominal_seconds=str(Fraction(n,60)),nominal_elapsed=Fraction(n,60)>=Fraction(2,5),
                 represented_elapsed_exact=Fraction(dt)*n>=Fraction(limit),
                 rounded_product_s=n*dt))
    boundary=trace[-2]
    require(boundary["tick"]==300 and boundary["nominal_elapsed"] and
            not boundary["represented_elapsed_exact"] and not boundary["asleep"] and
            (limit-boundary["after_repeated_add_s"])==math.ulp(limit) and
            boundary["rounded_product_s"]==limit,"boundary not reproduced")
    return dict(native_cli=meta,header=sha(path),body=213,nominal_rate_hz=60,nominal_quiet_s="2/5",
                represented_interval_s=str(Fraction(dt)),represented_threshold_s=str(Fraction(limit)),
                exact_difference_at_24_s=str(24*Fraction(dt)-Fraction(limit)),last_reset=276,
                last_reset_reason=reason(rows[276]),trace=trace,physical=r['physical'],
                warning="This is a clock diagnostic, not permission to re-score the original native run.")
if __name__=='__main__':
    p=ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    a=p.parse_args()
    print(json.dumps(inspect(a.folder.resolve()),sort_keys=True,indent=2,allow_nan=False))
