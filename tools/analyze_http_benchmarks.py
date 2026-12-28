#!/usr/bin/env python3
"""Recalculate HTTP bench metrics from raw archived Windows curl logs.

Private source archives are read locally; this script emits aggregate data only.
"""
from __future__ import annotations
import argparse,csv,io,re,zipfile,statistics,math,sys
from pathlib import Path

def percentile(values,p):
    ordered=sorted(values)
    if not ordered: return float('nan')
    pos=(len(ordered)-1)*p/100
    lo=int(math.floor(pos)); hi=int(math.ceil(pos))
    return ordered[lo]+(pos-lo)*(ordered[hi]-ordered[lo])

def decode(blob):
    if blob.startswith(b'\xff\xfe'): return blob.decode('utf-16')
    if blob.startswith(b'\xfe\xff'): return blob.decode('utf-16')
    if b'\x00' in blob[:80]: return blob.decode('utf-16-le')
    return blob.decode('utf-8-sig','replace')

def parse_http(zip_bytes, label):
    with zipfile.ZipFile(io.BytesIO(zip_bytes)) as z:
        names=[n for n in z.namelist() if re.search(r'-http\.txt$',n,re.I)]
        if len(names)!=1: raise ValueError(f'{label}: expected exactly one -http.txt, got {names}')
        lines=decode(z.read(names[0])).splitlines()
    rows=[]; seen=set(); bad=[]
    for line in lines:
        fields=line.strip().split()
        if len(fields)!=5 or not fields[0].isdigit() or len(fields[1])!=3 or not fields[1].isdigit():
            continue
        i,code=map(int,fields[:2])
        try:connect,ttfb,total=map(float,fields[2:])
        except ValueError:bad.append(line);continue
        if i in seen: raise ValueError(f'{label}: duplicate index {i}')
        seen.add(i); rows.append((i,code,connect*1000,ttfb*1000,total*1000))
    rows.sort()
    if not rows: raise ValueError(f'{label}: no measurements')
    totals=[x[4] for x in rows]; connects=[x[2] for x in rows]
    result={'test':label,'n':len(rows),'http_200':sum(x[1]==200 for x in rows),
            'first_index':rows[0][0],'last_index':rows[-1][0],
            'median_ms':percentile(totals,50),'p95_ms':percentile(totals,95),
            'p99_ms':percentile(totals,99),'p99_9_ms':percentile(totals,99.9),
            'max_ms':max(totals),'>50ms':sum(t>50 for t in totals),'>100ms':sum(t>100 for t in totals),
            '>1000ms':sum(t>1000 for t in totals),'max_connect_ms':max(connects)}
    return result

def iter_archives(root):
    p=root/'LuchClock-HANDOFF-20261221(1).zip'
    with zipfile.ZipFile(p) as z:
        for name in z.namelist():
            if name.endswith('-results.zip') or name.endswith('B1200.zip'):
                yield Path(name).name,z.read(name)
    for p in root.glob('*.zip'):
        if '-results' in p.name and not re.search(r'\(1\)',p.name):
            yield p.name,p.read_bytes()

def main():
    ap=argparse.ArgumentParser();ap.add_argument('--input',type=Path,required=True);ap.add_argument('--csv',type=Path,required=True);a=ap.parse_args()
    out=[];errors=[]
    for name,b in iter_archives(a.input):
        if 'IDLE' in name.upper():
            continue  # Intentional idle capture: no HTTP observations.
        try:out.append(parse_http(b,name.replace('-results.zip','').replace('.zip','')))
        except Exception as e: errors.append(f'{name}: {e}')
    out.sort(key=lambda r:r['test'])
    a.csv.parent.mkdir(parents=True,exist_ok=True)
    normalized=[]
    for r in out:
        normalized.append({
            'test':r['test'],'requests':r['n'],'http_200':r['http_200'],
            'median_total_ms':f"{r['median_ms']:.6f}",
            'p95_total_ms':f"{r['p95_ms']:.6f}",
            'p99_total_ms':f"{r['p99_ms']:.6f}",
            'p99_9_total_ms':f"{r['p99_9_ms']:.6f}",
            'max_total_ms':f"{r['max_ms']:.6f}",
            'total_over_50_ms':r['>50ms'],'total_over_100_ms':r['>100ms'],
            'total_over_1000_ms':r['>1000ms'],
            'max_connect_ms':f"{r['max_connect_ms']:.6f}"})
    with a.csv.open('w',newline='',encoding='utf-8') as f:
        w=csv.DictWriter(f,fieldnames=list(normalized[0]));w.writeheader();w.writerows(normalized)
    for r in out:print(f"{r['test'][:45]:45} {r['http_200']:5}/{r['n']:<5} med {r['median_ms']:8.3f} p99 {r['p99_ms']:8.3f} max {r['max_ms']:9.3f} >50 {r['>50ms']:4} >100 {r['>100ms']:3}")
    for e in errors: print('ERROR',e,file=sys.stderr)
if __name__=='__main__':main()
