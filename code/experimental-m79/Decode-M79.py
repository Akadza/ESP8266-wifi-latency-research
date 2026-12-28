"""Decode M79CAP/M79EV from an ESP serial log; no payload decryption.
Usage: python Decode-M79.py serial.txt > timeline.txt
Time relative to M78 arm, not RF airtime. Raw arguments retained.
"""
import sys
from pathlib import Path
KINDS={1:'ARM',2:'FETCH',3:'LMAC',4:'ENABLE',5:'DONE',6:'IDLE',7:'TX_START',8:'TX_SUCCESS',9:'TX_ERROR',10:'ACK_TIMEOUT',11:'CTS_TIMEOUT',12:'ALL_TIMEOUT',13:'COLLISION',14:'RTS_START',15:'RTS_ERROR',16:'TBTT',17:'QUEUE_STATE',18:'END'}
def signed_delta(c,base):return ((c-base+0x80000000)&0xffffffff)-0x80000000
def parse(lines):
    caps=[];current=None;bad=0;laststat=''
    for line in lines:
        if '[M79STAT] ' in line:laststat=line.split('[M79STAT] ',1)[1].strip()
        if '[M79CAP] ' in line:
            try:
                f=line.split('[M79CAP] ',1)[1].split()
                if len(f)!=10:raise ValueError()
                current={'slot':int(f[0]),**dict(zip(('gen','base','us','span','first','head','arm'),map(lambda x:int(x,16),f[1:8]))),'count':int(f[8]),'flags':int(f[9]),'events':[]}
                caps.append(current)
            except ValueError:bad+=1;current=None
        elif '[M79EV] ' in line:
            try:
                if current is None:raise ValueError()
                v=[int(x,16) for x in line.split('[M79EV] ',1)[1].split()]
                if len(v)!=7:raise ValueError()
                current['events'].append(v)
            except ValueError:bad+=1
    return caps,bad,laststat
def show(caps,bad,laststat):
    print('captures=%d malformed=%d laststat=%s'%(len(caps),bad,laststat))
    for c in caps:
        ev=c['events'];complete=len(ev)==c['count'] and all(v[0]==((c['first']+i)&0xffffffff) for i,v in enumerate(ev)) and ((c['head']-c['first'])&0xffffffff)==c['count']
        print('\nslot=%d gen=%08x span_ms=%.3f flags=%u complete=%s'%(c['slot'],c['gen'],c['span']/80000,c['flags'],complete))
        for idx,cycle,tag,p,a,b,states in ev:
            kind=tag&255;q=(tag>>8)&255;ps=(tag>>16)&31
            extra=''
            if kind in (2,3,5) and a!=0xffffffff and (a&3)==0:extra=' FC_candidate=%02x type=%d subtype=%d'%(a&255,(a>>2)&3,(a>>4)&15)
            if kind==17 and q==5:extra=' PP5head=%08x owner=%08x hw_top2=%04x'%(p,a,b)
            if kind==16 and q==254:extra=' schedule_snapshot delta_ms=%u at_rel_ms=%.3f'%(a,signed_delta(p,c['base'])/80000)
            print('%+10.3f ms %-14s q=%3d ps=%02x eb/raw=%08x a=%08x b=%08x states=%08x%s'%(signed_delta(cycle,c['base'])/80000,KINDS.get(kind,'UNKNOWN'),q,ps,p,a,b,states,extra))
if __name__=='__main__':show(*parse(Path(sys.argv[1]).read_text(encoding='utf-8',errors='replace').splitlines()))
