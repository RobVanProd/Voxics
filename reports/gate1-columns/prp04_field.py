"""Challenge the sampling-only hypothesis, never advance a World."""
from pathlib import Path
import json
import subprocess
import sys
import numpy as np
from prp04_shapes import Scene,angle,near,crossed,read,require


def line(p):
    return " ".join(map(str,p))+"\n"


def measure(d,exe):
    scene=Scene(read(d/"h6.csv"))
    t,s=36,3
    a,b=scene.pair(t,s)
    q=near(a,b)
    edges=crossed(a,b,q)
    results={}
    for k,source,target in (("a",a,b),("b",b,a)):
        point=np.array(edges["local_"+k])
        outward=edges["out_"+k]
        axis=int(np.argmin(np.abs(outward)))
        mask=sum(1<<(2*i+int(v<0)) for i,v in enumerate(outward) if i!=axis)
        samples=np.repeat(point[None,:],257,axis=0)
        samples[1:,axis]=source.h*((np.arange(256)+.5)/256+q[k][axis])
        pts=np.stack([target.local(source.point(x)) for x in samples])
        program=line([len(target.xyz),len(samples)])+"".join(map(line,target.xyz))+"".join(map(line,pts))
        raw=subprocess.check_output([exe],input=program,text=True)
        matrix=np.loadtxt(raw.splitlines())
        require(matrix.shape==(257,6),"missing field answers")
        angles=np.array([angle(mask,-source.R.T@target.R@row[2:5]) for row in matrix])
        margin=float(scene.select("N",t,s)[0][0])
        live=scene.select("S",t,s)
        live=[x for x in live if int(x[0])==(k=="b")]
        represented=[np.linalg.norm(point-np.array(x[9:12],float)) for x in live]
        in_range=(matrix[:,0]==0)&(matrix[:,1]<=margin)
        require(in_range[0],"exact pair not in field")
        results[k]=dict(edge_axis=axis,mask=mask,normal_in_true_cone_deg=angle(mask,outward),
                        public_at_crossing_m=float(matrix[0,1]),angle_deg=float(angles[0]),
                        nearest_in_range_native_anchor_m=float(min(represented,default=np.inf)),
                        dense_count=len(samples)-1,valid_in_range=int(in_range[1:].sum()),
                        cone_admissible=int((in_range[1:]&(angles[1:]<=5)).sum()),
                        best_in_range_angle_deg=float(angles[1:][in_range[1:]].min()),
                        minimum_field_gap_m=float(matrix[1:,1].min()))
    return results


if __name__=="__main__":
    print(json.dumps(measure(Path(sys.argv[1]),sys.argv[2]),sort_keys=True,indent=2,allow_nan=False))
