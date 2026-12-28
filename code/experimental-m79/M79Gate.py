"""Link-time SDK305 callsite and diagnostic-only boundary audit."""
import re,sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
import M78Gate as prior
CROSS={
 'lmacProcessTXStartData':[('wDev_ProcessFiq',0x1ae),('wDev_ProcessFiq',0x222)],
 'lmacProcessTxSuccess':[('wDev_ProcessFiq',0x352)],
 'lmacProcessTxError':[('wDev_ProcessFiq',0x389)],
 'lmacProcessAckTimeout':[('wDev_ProcessFiq',0x364)],
 'lmacProcessCtsTimeout':[('wDev_ProcessFiq',0x37d)],
 'lmacProcessAllTxTimeout':[('wDev_ProcessFiq',0x22b)],
 'lmacProcessCollisions':[('wDev_ProcessFiq',0x234)],
 'lmacProcessRtsStart':[('wDev_ProcessFiq',0x15d),('wDev_ProcessFiq',0x269)],
 'lmacProcessTxRtsError':[('wDev_ProcessFiq',0x372)],
 'lmacIsIdle':[('ppProcessTxQ',0x11)],
 'wDev_GetTxqCollisions':[('lmacProcessCollisions',0x10)]
}
DIRECT={
 'lmacProcessAckTimeout':[('lmacProcessTxError',0x5f)],
 'lmacProcessCtsTimeout':[('lmacProcessTxRtsError',0x7a)],
 'lmacProcessCollisions':[('lmacProcessTXStartData',0x70)],
 'lmacIsIdle':[('lmacTxDone',0x30)]
}
TBTT=[('ieee80211_hostap_send_beacon',0x2ac),('ieee80211_hostapd_beacon_txcb',0x2a),('ieee80211_hostap_attach',0xb4)]
def check(nm,dis,dump,stock=False):
    # -I drops script directory in embedded Python; main inserts it explicitly.
    def need(c,s):
        if not c:raise ValueError(s)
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
    def val(a):return int.from_bytes(bytes(mem[a+i] for i in range(4)),'little')
    def at(n,o):return code[syms[n][0]+o]
    def call(n,o,t):
        m=re.match(r'call0\s+([0-9a-fA-F]+)\s+<([^>]+)>',at(n,o)[1])
        need(m and int(m[1],16)==syms[t][0] and m[2]==t,f'{n}+{o:x} must call {t}')
    for n,o in TBTT:call(n,o,'wDev_Get_Next_TBTT' if stock else '__wrap_wDev_Get_Next_TBTT')
    # Verified existing SDK RMW of queue control at base-24*q+0x3c4.
    for n,o,h in [('wDev_EnableTransmit',0x06,'876c'),('wDev_EnableTransmit',0x08,'d17720'),('wDev_EnableTransmit',0x1c,'f12762'),('wDev_DisableTransmit',0,'846c'),('wDev_DisableTransmit',0x05,'d14420'),('wDev_DisableTransmit',0x10,'f12432'),('lmacSetTxFrame',0x21,'4068'),('lmacSetTxFrame',0x70,'015632'),('lmacTxFrame',0x6f,'092262'),('lmacTxFrame',0x75,'0638'),('wDev_GetTxqCollisions',6,'b02222')]:
        need(at(n,o)[0]==h,f'{n}+{o:x} layout mismatch')
    m=re.match(r'l32r\s+\w+,\s*([0-9a-fA-F]+)',at('wDev_EnableTransmit',0)[1])
    need(m and val(int(m[1],16))==0x3ff20a00,'queue MMIO base')
    m=re.match(r'l32r\s+\w+,\s*([0-9a-fA-F]+)',at('wDev_DisableTransmit',2)[1])
    need(m and val(int(m[1],16))==0x3ff20a00,'disable MMIO base')
    m=re.match(r'l32r\s+\w+,\s*([0-9a-fA-F]+)',at('lmacIsActive',0)[1])
    i=re.match(r'l32r\s+\w+,\s*([0-9a-fA-F]+)',at('lmacIsIdle',2)[1])
    need(m and i and val(int(m[1],16))+48==val(int(i[1],16)),'current LMAC context')
    need(at('lmacProcessTxSuccess',0x2b)[0]=='a608','current descriptor offset')
    report=prior.check(nm,dis,dump,stock,CROSS,DIRECT,() if stock else ('m79_irq',),False)
    if not stock:
        for name in ('m79_irq','m79_frame'):
            a,size=syms[name];need(0x40100000<=a<a+size<=0x40108000,name+' IRAM')
            body=[(pc,i) for pc,(_,i) in code.items() if a<=pc<a+size]
            for pc,i in body:
                op=i.split()[0]
                need(not op.startswith('call') and op not in ('jx','jx.n'),name+' unexpected transfer '+i)
                if op=='j':
                    dest=int(i.split()[1],16);need(a<=dest<a+size,name+' external jump')
                if op=='l32r':
                    m=re.match(r'l32r\s+\w+,\s*([0-9a-fA-F]+)',i)
                    need(m,name+' literal');loc=int(m[1],16)
                    need(0x40100000<=loc<0x40108000,name+' literal out of IRAM')
                    v=val(loc)
                    need(not 0x40200000<=v<0x40300000 and not 0x60000000<=v<0x70000000 and not 0x3ff00000<=v<0x3ffe8000,name+' unsafe literal '+hex(v))
            for pattern in (r'\brsil\b',r'\brsr(?:\.ccount\b|\s+\w+,\s*ccount\b)',r'\bwsr(?:\.ps\b|\s+\w+,\s*ps\b)',r'\brsync\b'):
                need(any(re.search(pattern,i) for _,i in body),name+' missing '+pattern)
        n='__wrap_wDev_Get_Next_TBTT';a,size=syms[n];dest=syms['wDev_Get_Next_TBTT'][0]
        need(any(a<=pc<a+size and re.match(r'call0\s+%x\b'%dest,i) for pc,(_,i) in code.items()),n+' missing original call')
        # Each new IRAM wrapper must actually call the audited shared helper.
        for n in CROSS:
            a,size=syms['__wrap_'+n];dest=syms['m79_irq'][0]
            need(any(a<=pc<a+size and re.match(r'call0\s+%x\b'%dest,i) for pc,(_,i) in code.items()),n+' missing IRQ journal call')
    return 'M79 linked full diagnostic gate OK: '+report+'; 3 TBTT callsites; queue control read layout checked'
if __name__=='__main__':
    try:print(check(*(Path(p).read_text(encoding='ascii',errors='replace') for p in sys.argv[1:4]),stock='--stock' in sys.argv[4:]))
    except Exception as e:print('M79 STOP:',e);sys.exit(1)
