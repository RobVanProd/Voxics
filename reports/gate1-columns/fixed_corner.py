"""Independent peak check from saved occupied-cell corner positions, not SDF samples."""
from itertools import product
import numpy as np
from verify import require

CORNERS=np.array(list(product((0.,1.),repeat=3)))
TOL=5e-12


def frame(b):
    require(b["kind"]=="Voxel" and not b["static"] and b["voxel_size_m"]>0 and
            b["occupied_voxel_fields"]==["x","y","z","packed_value"],"dynamic grid schema")
    occ=np.asarray(b["occupied_voxels"])
    cells=occ[:,:3]
    require(np.issubdtype(occ.dtype,np.integer) and occ.shape==(len(cells),4) and
            len(cells)>0 and np.all(occ[:,3]>0) and np.all((cells>=0)&(cells<b["voxel_dimensions"])) and
            len(np.unique(cells,axis=0))==len(cells),"occupancy")
    q=np.asarray(b["orientation_wxyz"])
    require(abs(q@q-1)<1e-11,"non-unit rotation")
    w,x,y,z=q/np.linalg.norm(q)
    # World transform from COM plus unit quaternion, not the snapshot's grid origin.
    u=np.array([x,y,z])
    def rot(local):
        t=2*np.cross(u,local)
        return local+w*t+np.cross(u,t)
    local_com=np.asarray(b["local_com"])
    pos=np.asarray(b["position_com"])
    h=b["voxel_size_m"]
    require(np.max(abs(pos-rot(local_com)-b["grid_transform"]["position"]))<TOL,
            "inconsistent COM versus grid origin")
    local=(cells[:,None,:]+CORNERS[None,:,:])*h
    return pos+rot(local-local_com),rot(np.eye(3))


def evaluate(a,b):
    va,ea=a
    vb,eb=b
    dirs=np.vstack((ea,eb,np.cross(ea[:,None,:],eb[None,:,:]).reshape(-1,3)))
    lengths=np.linalg.norm(dirs,axis=1)
    keep=lengths!=0
    axes=dirs[keep]/lengths[keep,None]
    # Explicitly project all eight corners of every occupied cube. Taking the
    # smaller separating translation, not intersection length, handles containment.
    pa=va@axes.T
    pb=vb@axes.T
    ab=pa.max(axis=1)[:,None,:]-pb.min(axis=1)[None,:,:]
    ba=pb.max(axis=1)[None,:,:]-pa.min(axis=1)[:,None,:]
    overlap=np.minimum(ab,ba).min(axis=2)
    depth=max(0.,float(np.max(overlap)))
    return depth,len(axes),len(va)*len(vb)


def challenge():
    eye=np.eye(3)
    cube=(CORNERS[None]*.1,eye)
    for dx,expected in ((0.,.1),(.075,.025),(.0749,.0251),(.175,0.)):
        shifted=(cube[0]+[dx,0,0],eye)
        depth,n,p=evaluate(cube,shifted)
        require(abs(depth-expected)<TOL and p==1 and n==12,"aligned control")
    # A small cube wholly inside a larger one needs a 0.06 translation
    # to get out, not an intersection length of 0.02.
    inner=(CORNERS[None]*.02+.04,eye)
    require(abs(evaluate(inner,cube)[0]-.06)<TOL,"containment")
    return ["coincident","touch_limit","over_limit","clear","contained"]


def pair(sat,floor):
    require(sat["peak_kind"]=="independent_voxel_sat" and
            floor["peak_kind"]=="occupied_corner_floor_intrusion","peak fields")
    a,b=map(frame,sat["bodies"])
    depth,naxes,npairs=evaluate(a,b)
    shifted=(b[0]+np.array([3.,0.,0.]),b[1])
    require(evaluate(a,shifted)[0]==0 and depth>TOL and
            abs(evaluate(b,a)[0]-depth)<TOL and abs(depth-sat["depth_m"])<TOL,
            "SAT mismatch or translated negative control failed")
    plane,body=floor["bodies"]
    require(plane["kind"]=="InfinitePlane" and plane["static"] and
            plane["position_com"]==[0,0,0],"floor geometry")
    verts,_=frame(body)
    intrusion=max(0.,-float(verts[:,:,1].min()))
    require(abs(intrusion-floor["depth_m"])<TOL and intrusion>TOL and
            (verts[:,:,1]+intrusion+.001).min()>0,"floor mismatch or lifted control")
    return dict(axes=naxes,cube_pairs=npairs,depth_m=round(depth,14),floor_m=round(intrusion,14),
                sat_tick=sat["tick"],floor_tick=floor["tick"],
                sat_pair=[b["id"] for b in sat["bodies"]],floor_body=body["id"])
