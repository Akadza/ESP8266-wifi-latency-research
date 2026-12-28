"""Audit call coverage and IRAM wrapper instructions of linked ESP8266 ELF."""
import re,sys
from pathlib import Path
CROSS={
 'ppFetchTxQFirstAvail':[('lmacContinueFrameExchangeSequence',0x90),('lmacContinueFrameExchangeSequence',0xc5),('lmacEndFailNoStart',0x21)],
 'lmacTxFrame':[('ppProcessTxQ',0x56)],
 'wDev_EnableTransmit':[('lmacContinueFrameExchangeSequence',0xf5),('lmacRetryTxFrame',0x31),('lmacTxFrame',0x11c),('lmacImrTxFrame',0x1e)],
 'ppEnqueueTxDone':[('lmacTxDone',0xe)]}
DIRECT={'lmacTxFrame':[('lmacRetryTxFrame',0xad),('lmacRetryTxFrame',0xcb)],'ppEnqueueTxDone':[('ppDiscardMPDU',0x12)]}
def check(nm,dis,dump,stock=False,cross=None,direct=None,helpers=(),require_context=True):
    cross=CROSS if cross is None else cross
    direct=DIRECT if direct is None else direct
    syms={};code={};mem={}
    for l in nm.splitlines():
        m=re.fullmatch(r'([0-9a-fA-F]+)\s+([0-9a-fA-F]+)\s+[tT]\s+(\S+)\s*',l)
        if m:syms[m[3]]=(int(m[1],16),int(m[2],16))
    for l in dis.splitlines():
        m=re.match(r'^\s*([0-9a-fA-F]+):\s+([0-9a-fA-F]+)\s+(.*)',l)
        if m:code[int(m[1],16)]=(m[2].lower(),m[3])
    for l in dump.splitlines():
        m=re.match(r'^\s*([0-9a-fA-F]{8})\s+((?:[0-9a-fA-F]{8}\s+){1,4})',l)
        if m:
            for i,b in enumerate(bytes.fromhex(m[2])):mem[int(m[1],16)+i]=b
    def need(c,s):
        if not c:raise ValueError(s)
    def iram(a):return 0x40100000<=a<0x40108000
    def call(n,o,t):
        a,size=syms[n];need(o<size,n+' offset')
        m=re.match(r'call0\s+([0-9a-fA-F]+)\s+<([^>]+)>',code[a+o][1])
        need(m and int(m[1],16)==syms[t][0] and m[2]==t,n+' +'+hex(o)+' must call '+t)
    for n,o,w in [('lmacInitAc',5,'b08220'),('lmacInitAc',8,'a08890'),('lmacInitAc',11,'044822'),('lmacTxFrame',0x108,'040c22'),('lmacTxFrame',0x111,'114c62'),('wDev_EnableTransmit',0x13,'f06792'),('wDev_EnableTransmit',0x2d,'f16762')]:
        need(code[syms[n][0]+o][0]==w,n+' field instruction '+hex(o))
    for original,sites in cross.items():
        w='__wrap_'+original
        a,size=syms[original];need(iram(a) and iram(a+size-1),original+' IRAM')
        for n,o in sites:call(n,o,original if stock else w)
        for n,o in direct.get(original,[]):call(n,o,original)
        if stock:continue
        a,size=syms[w];need(size>0 and iram(a) and iram(a+size-1),w+' IRAM')
        body=[(pc,ins) for pc,(_,ins) in sorted(code.items()) if a<=pc<a+size]
        need(body,w+' empty')
        transfers=0
        for i,(pc,ins) in enumerate(body):
            mnemonic=ins.split()[0]
            need(not mnemonic.startswith('callx'),w+' indirect call')
            if mnemonic in ('jx','jx.n'):
                need(i>0,w+' unbound tail')
                prevpc,prev=body[i-1]
                m=re.match(r'l32r\s+(\w+),\s*([0-9a-fA-F]+)',prev)
                j=re.match(r'jx(?:\.n)?\s+(\w+)',ins)
                need(m and j and m[1]==j[1] and prevpc+3==pc,w+' unbound tail')
                loc=int(m[2],16);need(iram(loc),w+' tail literal outside IRAM')
                v=int.from_bytes(bytes(mem[loc+k] for k in range(4)),'little')
                need(v==syms[original][0],w+' tail to wrong function')
                for otherpc,other in body:
                    if otherpc==pc:continue
                    op=other.split()[0]
                    if op.startswith('b') or op=='j':
                        dest=re.search(r'([0-9a-fA-F]+)\s+<[^>]+>\s*$',other)
                        need(not dest or int(dest[1],16)!=pc,w+' jump bypasses tail literal')
                transfers+=1
            if mnemonic in ('call0','j'):
                m=re.match(r'\S+\s+([0-9a-fA-F]+)',ins);need(m,w+' undecodable transfer')
                dest=int(m[1],16)
                if mnemonic=='j' and a<=dest<a+size:continue
                need(dest==syms[original][0] or dest in [syms[h][0] for h in helpers],w+' external transfer '+ins)
                if dest==syms[original][0]:transfers+=1
            if mnemonic=='l32r':
                m=re.match(r'l32r\s+\w+,\s*([0-9a-fA-F]+)',ins);need(m,w+' undecodable literal')
                loc=int(m[1],16);need(iram(loc),w+' literal outside IRAM')
                v=int.from_bytes(bytes(mem[loc+i] for i in range(4)),'little')
                need(v<0x3ffe8000 or 0x3ffe8000<=v<0x40000000 or iram(v) or v==0x40000000 or v>=0xffff0000,w+' unknown literal '+hex(v))
                need(not 0x40200000<=v<0x40300000 and not 0x60000000<=v<0x70000000,w+' flash/MMIO literal')
        need(transfers>=1,w+' original transfer absent')
        for pattern in (r'\brsil\b',r'\brsr(?:\.ccount\b|\s+\w+,\s*ccount\b)',r'\bwsr(?:\.ps\b|\s+\w+,\s*ps\b)',r'\brsync\b'):
            if require_context:need(any(re.search(pattern,i) for _,i in body),w+' missing '+pattern)
    return f'Boundary gate OK: {sum(map(len,cross.values()))} cross-object sites, {sum(map(len,direct.values()))} same-object sites excluded; '+('M77 stock reference' if stock else f'{len(cross)} IRAM wrappers')
if __name__=='__main__':
    try:print(check(*(Path(p).read_text(encoding='ascii',errors='replace') for p in sys.argv[1:4]),stock='--stock' in sys.argv[4:],helpers=() if '--stock' in sys.argv[4:] else ('m79_irq','m79_frame')))
    except Exception as e:print('M78 STOP:',e);sys.exit(1)
