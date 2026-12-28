#!/usr/bin/env python3
"""Verify selected PHY receiver and interval counts from original desktop archive."""
import csv,re,zipfile,sys
from pathlib import Path
MAP=[
('50a-repeat','test50a-repeat-serial.txt','test50a-screen-rx-20261210-094130.txt'),
('50b','test50b-serial.txt','test50b-screen-rx-20261210-100258.txt'),
('50c','test50c-serial.txt','test50c-screen-rx-20261210-103430.txt'),
('50c-full','test50c-full-serial.txt','test50c-full-rx-20261210-104614.txt'),
('50d','test50d-serial.txt','test50d-screen-rx-20261210-135603.txt'),
('51a','test51a-serial.txt','test51a-screen-rx-20261210-114508.txt'),
('51b','test51b-serial.txt','test51b-screen-rx-20261210-124516.txt'),
('51c','test51c-serial.txt','test51c-screen-rx-20261210-131839.txt'),
('51d','test51d-serial.txt','test51d-screen-rx-20261210-133548.txt'),
('52a','test52a-serial.txt','test52a-screen-rx-20261210-142115.txt'),
('52b','test52b-serial.txt','test52b-screen-rx-20261210-143612.txt'),
('52c','test52c-serial.txt','test52c-screen-rx-20261210-145143.txt'),
('52d','test52d-serial.txt','test52d-screen-rx-20261210-150800.txt'),
('52e-full','test52e-ch8-new-serial.txt','test52e-full-rx-20261210-161929.txt')]
def decode(b):return b.decode('utf-16' if b[:2] in (b'\xff\xfe',b'\xfe\xff') else 'utf-8-sig',errors='replace')
def main():
    root=Path(__file__).resolve().parents[1]
    expected={r['run']:r for r in csv.DictReader((root/'data/processed/phy-udp-tests.csv').open())}
    with zipfile.ZipFile(sys.argv[1]) as z, open(sys.argv[2],'w',newline='') as f:
        w=csv.writer(f); w.writerow(['run','index','udp_observed','mac_start','mac_success','ack_timeout','cts_timeout','rts','error'])
        for label,sn,rn in MAP:
            s=decode(z.read(sn)); r=decode(z.read(rn))
            a=[tuple(map(int,m)) for m in re.findall(r'\[AUTO46MAC\] seq=(\d+) start=(\d+) success=(\d+) ack=(\d+) cts=(\d+) rts=(\d+) error=(\d+)',s)]
            ids={int(i) for i in re.findall(r'^RX seq=(\d+)',r,re.M)}
            summaries=re.findall(r'SUMMARY expected=(\d+) received=(\d+) missing=(\d+) duplicates=(\d+) invalid=(\d+)',r)
            n,received,*_=map(int,summaries[-1]);start=15001 if n==1200 else 17001
            index=set(range(start,start+n))
            a=[x for x in a if x[0] in index]
            assert len(a)==n and len({x[0] for x in a})==n,(label,len(a),n)
            assert len(ids & index)==received,(label,len(ids & index),received)
            sums=[sum(x[j] for x in a) for j in range(1,5)]
            e=expected[label]; ref=[int(e[k]) for k in ('mac_start','mac_success','ack_timeout','cts_timeout')]
            print(label,n,received,sums,'MATCH' if sums==ref else 'DIFFERENT')
            assert sums==ref and (n,received)==(int(e['expected']),int(e['received'])), (label,sums,ref)
            for x in sorted(a):w.writerow([label,x[0]-start+1,int(x[0] in ids),*x[1:]])
if __name__=='__main__':main()
