"""Fail-closed linked SDK305 layout audit; no patching performed here."""
import re,sys
from pathlib import Path
def check(nm, dump):
    syms={}
    for line in nm.splitlines():
        m=re.fullmatch(r'([0-9a-fA-F]+)\s+([0-9a-fA-F]+)\s+[bBdDtT]\s+(\S+)\s*',line)
        if m:syms[m[3]]=(int(m[1],16),int(m[2],16))
    mem={}
    for line in dump.splitlines():
        m=re.match(r'^\s*([0-9a-fA-F]{8})\s+((?:[0-9a-fA-F]{8}\s+){1,4})',line)
        if m:
            a=int(m[1],16)
            for i,b in enumerate(bytes.fromhex(m[2])):mem[a+i]=b
    def need(cond,msg):
        if not cond: raise ValueError(msg)
    def sym(n,size):
        a,s=syms[n];need(s==size,n+' size');return a
    def read(a,n):return bytes(mem[a+i] for i in range(n))
    def code(n,off,h):need(read(syms[n][0]+off,len(bytes.fromhex(h)))==bytes.fromhex(h),n+' instruction delta '+hex(off))
    def literal(n,off,op):
        a=syms[n][0]+off;b=read(a,3);need(b[0]==op,n+' L32R opcode')
        loc=((a+3)&~3)+(int.from_bytes(b[1:],'little')-65536)*4
        return int.from_bytes(read(loc,4),'little')
    root=sym('pTxRx_150',4);ctx=sym('TxRxCxt_293',0x16c);inst=sym('our_instances_92',0x120)
    wd=sym('soft_wdt_interval',4)
    need(root==wd+16,'PP root relation')
    for a,n in ((ctx,0x16c),(inst,0x120),(root,4)):
        need(a%4==0 and 0x3ffe8000<=a<=0x40000000-n,'DRAM range')
    need(literal('ppFetchTxQFirstAvail',3,0x41)==wd,'PP queue root')
    need(literal('ppEnqueueTxDone',25,0x31)==wd,'TX done root')
    need(literal('lmacTxFrame',7,1)==inst,'LMAC array root')
    need(literal('lmacIsIdle',2,0x51)==inst,'LMAC idle root')
    # Xtensa little-endian bytes: 32-byte PP queue stride and head +24,
    # LMAC 36-byte stride, EB pointer +0 and state +17, done tail +0x12c.
    code('ppFetchTxQFirstAvail',6,'4844 b05211 5a44 320427 2864')
    code('lmacTxFrame',10,'30c3b0 00cca0 020c11')
    code('lmacTxFrame',0x30,'290c')
    code('lmacIsIdle',5,'2042b0 5044a0 420411')
    code('ppEnqueueTxDone',0x1c,'02c220 3843 0c05 42234b 5982 2904 02634b')
    return f'M76 linked layout OK: PP root={root:08x}, context={ctx:08x}, LMAC={inst:08x}'
if __name__=='__main__':
    try: print(check(Path(sys.argv[1]).read_text(encoding='ascii',errors='replace'),Path(sys.argv[2]).read_text(encoding='ascii',errors='replace')))
    except Exception as e: print('M76 STOP:',e);sys.exit(1)
