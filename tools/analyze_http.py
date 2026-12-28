#!/usr/bin/env python3
"""Compute HTTP timing summaries from a local five-column curl log."""
import sys, json, math, collections
from pathlib import Path
def analyze(path):
    b = Path(path).read_bytes()
    s = b.decode('utf-16' if b.startswith((b'\xff\xfe',b'\xfe\xff')) else 'utf-16-le' if b'\x00' in b[:80] else 'utf-8-sig')
    rows = {}
    for line in s.splitlines():
        f = line.split()
        if len(f)!=5 or not f[0].isdigit() or len(f[1])!=3 or not f[1].isdigit():
            continue
        i=int(f[0])
        if i in rows: raise ValueError('duplicate index')
        times=[float(x)*1000 for x in f[2:]]
        if not all(math.isfinite(x) and x>=0 for x in times): raise ValueError('invalid timing')
        rows[i]=(int(f[1]),*times)
    if not rows or sorted(rows)!=list(range(1,len(rows)+1)): raise ValueError('missing indices')
    t=sorted(r[3] for r in rows.values())
    def p(q):
        k=(len(t)-1)*q/100
        a,b=math.floor(k),math.ceil(k)
        return t[a]+(t[b]-t[a])*(k-a)
    return dict(requests=len(t),status=dict(collections.Counter(r[0] for r in rows.values())),median_ms=p(50),p95_ms=p(95),p99_ms=p(99),p999_ms=p(99.9),max_ms=max(t),over50ms=sum(x>50 for x in t),over100ms=sum(x>100 for x in t),over1000ms=sum(x>1000 for x in t))
if __name__=='__main__': print(json.dumps(analyze(sys.argv[1]),indent=2))
