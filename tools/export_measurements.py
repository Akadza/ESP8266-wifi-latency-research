#!/usr/bin/env python3
"""Extract timing-only records from the authorized desktop ZIP. No packet data or identifiers."""
import argparse,csv,gzip,io,re,zipfile
from decimal import Decimal
from pathlib import Path

def micro(s):
    return int(Decimal(s)*1000000) if s else ''

def parse(blob):
    s=blob.decode('utf-16' if blob[:2] in (b'\xff\xfe',b'\xfe\xff') else 'utf-8-sig')
    rows=[]
    for line in s.splitlines():
        p=re.fullmatch(r'\s*(\d+) (\d{3}) (\d+\.\d+) (\d+\.\d+) (\d+\.\d+)\s*',line)
        if p:
            i,code,c,t,tot=p.groups()
            rows.append((int(i),int(code),micro(c),micro(t),micro(tot)))
            continue
        d=dict(re.findall(r'\b(seq|trial|HTTP|connect|ttfb|time|total)=([\d.]+)',line))
        if 'HTTP' in d and ('seq' in d or 'trial' in d) and ('time' in d or 'total' in d):
            rows.append((int(d.get('seq',d.get('trial'))),int(d['HTTP']),micro(d.get('connect')),micro(d.get('ttfb')),micro(d.get('time',d.get('total')))))
    if not rows or len({r[0] for r in rows})!=len(rows): raise ValueError('empty or duplicate indices')
    return sorted(rows)

def main():
    ap=argparse.ArgumentParser();ap.add_argument('archive',type=Path);ap.add_argument('output',type=Path);a=ap.parse_args()
    with zipfile.ZipFile(a.archive) as z, a.output.open('wb') as f, gzip.GzipFile(fileobj=f,mode='wb',mtime=0,filename='') as gz, io.TextIOWrapper(gz,encoding='utf-8',newline='') as out:
        w=csv.writer(out,lineterminator='\n');w.writerow(['run','index','http_status','connect_us','ttfb_us','total_us'])
        for n in sorted(z.namelist()):
            if not n.endswith('-http.txt'): continue
            label=Path(n).name.removesuffix('-http.txt')
            if not re.fullmatch(r'[A-Za-z0-9-]+',label): raise ValueError('Unexpected label')
            rows=parse(z.read(n))
            for r in rows:w.writerow((label,*r))
            print(label,len(rows),sum(r[1]==200 for r in rows))
if __name__=='__main__':main()
