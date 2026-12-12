#!/usr/bin/env python3
"""Reconstruct every W2 diagnostic/replay output, including plane controls."""
import argparse
import csv
from observe import DIR,Path,load,read,require
from receiver_score import normalize,records,sha_bytes


def pack(source):
    with (DIR/'history-planes.csv').open('x') as f:
        w=csv.writer(f,lineterminator='\n')
        w.writerow(['tick',*range(4)])
        planes=[[b for a,b in normalize(source/(str(i)+'.log'))[1]] for i in range(4)]
        for i,x in enumerate(zip(*planes,strict=True),1):w.writerow([i,*x])
    # Unreported raw-mode wall spans serve only to recreate the proof digest.
    with (DIR/'history-proof.csv').open('x') as f:
        lines=(source/'raw.log').read_text().splitlines()
        require(len(lines)==721,'unexpected oracle rows')
        w=csv.writer(f,lineterminator='\n')
        w.writerow(['tick','plane_ns',*[k for k in lines[360].split(',') if k.endswith('_ns')]])
        for x,y in zip(lines[:360],csv.DictReader(lines[360:]),strict=True):
            w.writerow([y['tick'],x.split()[-1],*[v for k,v in y.items() if k.endswith('_ns')]])


def verify():
    h=load(DIR/'history.json')
    planes=read(DIR/'history-planes.csv')
    proof=read(DIR/'history-proof.csv')
    joined=read(DIR/'history.csv')
    with (DIR/'receiver-work.csv').open() as f:
        work=[['F',*t[1:]] for t in csv.reader(f) if t[0]=='A']
    for i,r in enumerate([*h['receipts'],h['reference']]):
        rows=joined[360*i:360*i+360] if i<4 else joined[:360]
        fields=[k for k in rows[0] if k!='run']
        lines=[','.join(fields)]
        ns=[]
        for tick,(row,b,x) in enumerate(zip(rows,planes,proof,strict=True),1):
            require(int(row['tick'])==int(x['tick'])==int(b['tick'])==tick,'wrong tick')
            q=row if i<4 else row|x
            ns.append((q['all_ns'],b[str(i)] if i<4 else q['plane_ns']))
            lines.append(','.join(q[k] for k in fields))
        header=records(work,ns)
        blob=header+('\n'.join(lines)+'\n').encode()
        require(sha_bytes(header)==r['clocksha'] and sha_bytes(blob)==r['log'],'digest mismatch')
    print('All five W2 output streams reconstructed exactly.')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--pack',type=Path)
    opts=p.parse_args()
    if opts.pack:pack(opts.pack)
    verify()
