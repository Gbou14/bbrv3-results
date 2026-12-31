#!/usr/bin/env python3
"""inflight_hi median (packets), cut count and ProbeBW_UP entries, flow 0, 5-30 s.
Usage: inflight_hi_stats.py 5 <run.csv.bbr.csv.gz>...  (5 = ProbeBW_UP mode code)."""
import gzip, csv, statistics, sys
def stats(p):
    hi=[]; cuts=0; ups=0; prev=None; prevph=None
    for r in csv.DictReader(gzip.open(p,'rt')):
        t=float(r['t'])
        if r['flow']!='0' or t<5 or t>30: continue
        v=float(r['inflight_hi'])
        if v>=4294967295: v=None
        if v is not None:
            hi.append(v)
            if prev is not None and v<prev: cuts+=1
            prev=v
        ph=(r['mode'],r['phase'])
        if prevph is not None and ph!=prevph and r['mode']==UP: ups+=1
        prevph=ph
    m=statistics.median(hi) if hi else None
    return m, cuts, ups
UP=sys.argv[1]
for p in sys.argv[2:]:
    m,c,u=stats(p)
    print(p.split('/')[-3], m if m is None or m<5000 else round(m/1448,1), c, u)
