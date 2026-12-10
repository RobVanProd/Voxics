#!/usr/bin/env python3
"""Plot recorded engine body snapshot geometry. Optional dependency: Pillow."""
import argparse
import csv
import math
from collections import defaultdict
from PIL import Image, ImageDraw, ImageFont

def add(a,b): return tuple(x+y for x,y in zip(a,b))
def dot(a,b): return sum(x*y for x,y in zip(a,b))
def cross(a,b): return (a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])
def rot(q,v):
    u=q[1:]; t=tuple(2*x for x in cross(u,v))
    return add(v,add(tuple(q[0]*x for x in t),cross(u,t)))
def unit(v):
    n=math.sqrt(dot(v,v));return tuple(x/n for x in v)
def font(n=16):
    try: return ImageFont.truetype('DejaVuSans.ttf',n)
    except OSError:return ImageFont.load_default(size=n)

def draw_file(inp,trace,out):
    frames=defaultdict(list)
    with open(inp,newline='') as f:
        for row in csv.DictReader(f):
            frames[(row['case'],int(row['tick']))].append(row)
    with open(trace,newline='') as f: released=[row for row in csv.DictReader(f) if row['case']=='bridge']
    if not released: raise ValueError('Missing bridge time series')
    initial_free=[float(v['world_y']) for v in frames['bridge',0] if v['anchored']=='0']
    # This fixture's free cube has uniform material (test_fragment_handoff).
    drop=sum(initial_free)/len(initial_free)-float(released[-1]['com_y'])
    sleep=next((row['tick'] for row in released if row['sleeping']=='1'),'not observed')
    W,H=1356,816; image=Image.new('RGB',(W,H),'#101c26');pen=ImageDraw.Draw(image)
    pen.text((28,19),'VOXICS   /   One voxel edit, two outcomes',font=font(30),fill='#f4f8f9')
    pen.text((29,65),'Engine snapshots from a single connected 162-cell fixture. Each edit removes one cell.',font=font(17),fill='#c2ced4')
    view=unit((.48,.38,1)); right=unit((view[2],0,-view[0])); up=unit(cross(view,right))
    scale=165
    leg=[]
    for case,kind in (('side','SIDE CUT'),('bridge','BRIDGE CUT')):
        occupied=frames[case,0]; fixed=sum(v['anchored']=='1' for v in occupied);free=len(occupied)-fixed
        leg.append((case,kind+f'  /  {fixed} fixed'+(f' + {free} free' if free else '')))
    for r,(case,label) in enumerate(leg):
        for c,(tick,title) in enumerate(((0,'After edit'),(12,'After 0.20 seconds'),(180,'Three seconds'))):
            rows=frames[case,tick]
            if len(rows)!=161:raise ValueError(f'Expected 161 measured cells at {case}:{tick}; got {len(rows)}')
            lx,ty=25+c*440,105+r*313
            pen.rounded_rectangle((lx,ty,lx+426,ty+303),radius=10,fill='#1d2d3a',outline='#314958')
            def project(p):return (lx+114+scale*dot(p,right),ty+226-scale*dot(p,up))
            # The recorded fixture includes the engine's static plane at world y=0.
            for i in range(-1,8):
                a=i*.25
                for pair in [((a,0,-.15),(a,0,.75)),((0,0,a),(1.55,0,a))]:
                    # Confine guides to the scene footprint.
                    if pair[0][0]==0 and not 0<=a<=.75: continue
                    pen.line([project(p) for p in pair],fill='#304552',width=1)
            keys={(int(v['body']),int(v['x']),int(v['y']),int(v['z'])) for v in rows}
            faces=[]
            for v in rows:
                body=int(v['body']); p=tuple(int(v[i]) for i in ('x','y','z'))
                mid=tuple(float(v['world_'+i]) for i in ('x','y','z'))
                q=tuple(float(v[i]) for i in ('qw','qx','qy','qz')); h=float(v['edge'])/2
                color=(75,189,191) if int(v['anchored']) else (248,170,75)
                for ax in range(3):
                    for s in (-1,1):
                        n=[0,0,0];n[ax]=s
                        if (body,*add(p,n)) in keys:continue
                        normal=rot(q,n)
                        if dot(normal,view)<=0:continue
                        vertices=[]
                        for a,b in ((-1,-1),(-1,1),(1,1),(1,-1)):
                            loc=[0.,0.,0.];loc[ax]=s*h;loc[(ax+1)%3]=a*h;loc[(ax+2)%3]=b*h
                            vertices.append(add(mid,rot(q,loc)))
                        bright=.65+.34*max(0,dot(normal,unit((.35,.85,.47))))
                        fill=tuple(int(x*bright) for x in color);edge=tuple(int(x*.68) for x in fill)
                        faces.append((sum(dot(pt,view) for pt in vertices),[project(pt) for pt in vertices],fill,edge))
            for _,poly,fill,edge in sorted(faces,key=lambda f:f[0]):pen.polygon(poly,fill=fill,outline=edge)
            pen.text((lx+13,ty+10),title+'   /   tick '+str(tick),font=font(17),fill='#f4f8f9')
            pen.text((lx+13,ty+35),label,font=font(13),fill='#79d9d3' if r==0 else '#fcc47a')
    pen.text((29,747),f'Teal = explicitly anchored. Amber = free body. Measured drop: {drop:.3f} m. First asleep at tick {sleep}.',font=font(17),fill='#ecf0ef')
    pen.text((29,780),'Headless post-edit handoff in a fresh world, not a game renderer, live fracture, or stress solver.',font=font(15),fill='#a7b9c3')
    image.save(out)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('geometry_csv');p.add_argument('trace_csv');p.add_argument('output_png')
    a=p.parse_args();draw_file(a.geometry_csv,a.trace_csv,a.output_png)
