#!/usr/bin/env python3
"""Counter conservation across W0 full A2 and W3 independent direct-program labels."""
from collections import Counter
from observe import DIR,sha,read,load,json,require
from clocks import WINDOWS


def integrate():
    q=load(DIR/'program-ready.json')
    w=load(DIR/'profile.json')
    require(w['profile']==sha(DIR/'profile.csv') and w['tape']==q['proof']['tape'],'not same oracle')
    profiles=read(DIR/'profile.csv')
    out={}
    for region,window in WINDOWS.items():
        info=q['independent']['windows'][region]
        bins=range(1,361)[window]
        totals=[]
        for run in range(4):
            c=Counter()
            for row in profiles:
                if int(row['run'])!=run or int(row['tick']) not in bins or row['part'] not in ('sample_packet','patch_packet'):
                    continue
                for name in ('items','emits','rejects'):
                    c[row['part']+'_'+name]+=int(row[name])
            totals.append(c)
        require(all(x==totals[0] for x in totals),'unstable W0 work')
        t=totals[0]
        require(t['sample_packet_emits']+t['patch_packet_emits']==info['raw'] and
                info['direct']==info['sample']+info['patch'] and
                info['direct']+info['aliases']==info['raw']+info['rejected'],'accounting drift')
        physical=info['sample']+info['patch']+info['aliases']
        t['original']=t['sample_packet_items']+t['patch_packet_items']
        t['skip_cutoff']=t['original']-physical
        t['virtual']=info['aliases']
        t['direct_projection']=info['direct']
        t['direct_fraction']=info['direct']/t['original']
        t['post_cutoff_fraction']=physical/t['original']
        t['projected_sample_fraction']=info['sample']/t['sample_packet_items']
        t['patch_inside_fraction']=(info['patch']+info['aliases'])/t['patch_packet_items']
        t['non_emission']=info['rejected']
        t['redundant_events']=t['sample_packet_rejects']+t['patch_packet_rejects']-info['rejected']
        t['unrolled_bytes']=24*info['calls']+40*info['direct']+16*info['aliases']
        require(info['source_bytes']==t['unrolled_bytes'] and t['skip_cutoff']>=0,'inconsistent payload')
        out[region]=t
    require(out['full']['unrolled_bytes']+16==q['proof']['program']['bytes'],'extra data')
    return out


if __name__=='__main__':print(json.dumps(integrate(),sort_keys=True,indent=2))
