"""Audit actual linked call sites and status field instructions; no binary changes."""
import re,sys
from pathlib import Path
def check(nm,dis,stock=False):
    syms={}
    for l in nm.splitlines():
        m=re.fullmatch(r'([0-9a-fA-F]+)\s+([0-9a-fA-F]+)\s+[tT]\s+(\S+)\s*',l)
        if m:syms[m[3]]=(int(m[1],16),int(m[2],16))
    code={}
    for l in dis.splitlines():
        m=re.match(r'^\s*([0-9a-fA-F]+):\s+([0-9a-fA-F]+)\s+(.*)',l)
        if m:code[int(m[1],16)]=(m[2].lower(),m[3])
    def need(c,s):
        if not c:raise ValueError(s)
    def op(name,off,word):
        a,n=syms[name];need(off<n and code[a+off][0]==word,name+' instruction '+hex(off))
    def call(name,off,target):
        a,n=syms[name]; need(off<n,name+' offset')
        w,ins=code[a+off]
        m=re.match(r'call0\s+([0-9a-fA-F]+)\s+<([^>]+)>',ins)
        need(m and int(m[1],16)==syms[target][0] and m[2]==target,name+' must call '+target)
    # completion byte and short/long retry extraction, from actual M76 linked code.
    op('lmacRecycleMPDU',0x18,'0f4402')
    op('lmacDiscardMSDU',0x22,'0f42d2')
    op('lmacProcessShortRetryFail',0x61,'542820')
    op('lmacProcessLongRetryFail',0x4d,'54aea0')
    op('tcp_rexmit_rto_prepare',3,'212232')
    op('tcp_rexmit_rto_prepare',0x36,'202d22')
    op('tcp_rexmit_rto_commit',6,'560232')
    op('tcp_rexmit_rto_commit',0x11,'564232')
    op('tcp_slowtmr',0x138,'2a5d22')
    # timer route crosses tcp.o -> tcp_out.o; input route crosses tcp_in.o -> tcp_out.o.
    call('tcp_slowtmr',0x16f,'tcp_rexmit_rto_commit' if stock else '__wrap_tcp_rexmit_rto_commit')
    call('tcp_input',0x729,'tcp_rexmit_rto' if stock else '__wrap_tcp_rexmit_rto')
    return 'M77 linked status and RTO gate OK ('+('stock reference' if stock else 'both wrappers')+')'
if __name__=='__main__':
    try: print(check(Path(sys.argv[1]).read_text(encoding='ascii',errors='replace'),Path(sys.argv[2]).read_text(encoding='ascii',errors='replace')))
    except Exception as e: print('M77 STOP:',e);sys.exit(1)
