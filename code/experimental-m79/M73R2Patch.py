#!/usr/bin/env python3
"""Offline, fail-closed one-block patch for the pinned SDK305 linked test ELF.
Never writes the source ELF, source BIN, SDK libraries, or device.
"""
import argparse, hashlib, json, os, re, shutil, struct, subprocess, sys, tempfile
from pathlib import Path

START=0x205
END=0x22a
STOCK=bytes.fromhex('68119c66822111720c0180009037671192105f909ac0e619084697ff222111200090a2505f')
# 205 load flag, 207 load node, 20a compute slot, 20d skip comparison if
# unknown node, 20f load FC, 212 skip non-Retry, 215 load previous SC,
# 218 sub, 21b shift left 16, 21e signed positive branch, 221 SDK drop,
# 224 unreachable padding, 227 unchanged original store.
PATCH=bytes.fromhex('68118221118000909c66720c0137671192105f909ac0009911e619058696ff000000a2505f')
SDK_HASHES={'libpp.a':'9b4865045bcc78116e7e8f042e1993b9376dd9659290d17c0ace468b50a3d36d',
'libnet80211.a':'7725959a1570633cd91ce034144da44c783011ec1353aea0c509d2a6e813f94f',
'libphy.a':'93853fa02cbd4c1ed18bc38562cd1489e7024ceac0a9c5082fa3732f5a67f99a',
'libmain.a':'1cfb74101cb268fec5ffbe4919a7c56a07d6d5fb51c94ee9080ab659adaa1592'}

def require(ok,msg):
    if not ok: raise RuntimeError(msg)

def sha(b): return hashlib.sha256(b).hexdigest()

def emulate_compare(cur,prev):
    # Equivalent to sub / slli 16 / bgei 1 in the linked patch.
    word=((cur-prev)<<16)&0xffffffff
    signed=word if word<0x80000000 else word-0x100000000
    return signed>=1

def tool(tool_dir,name):
    f=Path(tool_dir)/('xtensa-lx106-elf-'+name+('.exe' if os.name=='nt' else ''))
    require(f.is_file(),'Missing '+str(f))
    return str(f)

def run(args):
    p=subprocess.run([str(a) for a in args],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,check=True)
    return p.stdout.decode('utf-8','replace')

def locate_elf(data,addr,size):
    # ELF32 little endian executable Xtensa; locate the one executable
    # allocated section that holds the patch. No offsets guessed.
    require(len(data)>=52 and data[:7]==b'\x7fELF\x01\x01\x01','Not little-endian ELF32')
    require(struct.unpack_from('<HH',data,16)==(2,94),'Not executable Xtensa ELF')
    shoff=struct.unpack_from('<I',data,32)[0]
    ents,n,strings=struct.unpack_from('<HHH',data,46)
    require(ents==40 and 0<n<4096 and 0<=strings<n and shoff+ents*n<=len(data),'Invalid section table')
    sections=[struct.unpack_from('<10I',data,shoff+i*ents) for i in range(n)]
    strsec=sections[strings]; require(strsec[4]+strsec[5]<=len(data),'Invalid shstrtab')
    strtab=data[strsec[4]:strsec[4]+strsec[5]]
    matches=[]
    for name,typ,flags,base,off,length,*_ in sections:
        if typ==1 and flags&6==6 and base<=addr and addr+size<=base+length:
            require(off+length<=len(data),'Section outside file')
            require(strtab[name:].split(b'\0',1)[0]==b'.irom0.text','Unexpected executable section')
            matches.append(off+addr-base)
    require(len(matches)==1,'Expected one .irom0.text mapping')
    return matches[0]

def instruction_rows(dis):
    rows={}
    for line in dis.splitlines():
        m=re.match(r'^\s*([0-9a-fA-F]+):\s+([0-9a-fA-F]{4,8})\s+([a-z0-9.]+)(?:\s+(.*))?$',line)
        if m:
            rows[int(m[1],16)]=(m[2].lower(),m[3],(m[4] or '').strip())
    return rows

def verify_dis(dis,base,patched):
    rows=instruction_rows(dis)
    def check(offset,hexcode,mnemonic,operand=None,target=None):
        row=rows.get(base+offset)
        require(row is not None and row[:2]==(hexcode,mnemonic),
                'Unexpected disassembly at +%03x: %r'%(offset,row))
        if operand is not None:
            require(re.sub(r'\s+','',row[2])==operand,'Operand mismatch at +%03x: %s'%(offset,row[2]))
        if target is not None:
            # Match full resolved address, not just symbol text.
            require(re.search(r'(?<![0-9a-fA-F])%x\s+<'%(base+target),row[2]) is not None,
                    'Branch target mismatch at +%03x: %s'%(offset,row[2]))
    check(0x205,'1168','l32i.n','a6,a1,4')
    if patched:
        check(0x207,'112182','l32i','a8,a1,68')
        check(0x20a,'900080','addx2','a0,a0,a8')
        check(0x20d,'669c','beqz.n',target=0x227)
        check(0x20f,'010c72','l8ui','a7,a12,1')
        check(0x21b,'119900','slli','a9,a9,16')
        check(0x21e,'0519e6','bgei',target=0x227)
        check(0x221,'ff9686','j',target=0x7f)
        check(0x224,'000000','ill')
    else:
        check(0x207,'669c','beqz.n',target=0x221)
        check(0x209,'112182','l32i','a8,a1,68')
        check(0x20c,'010c72','l8ui','a7,a12,1')
        check(0x20f,'900080','addx2','a0,a0,a8')
        check(0x21b,'0819e6','bgei',target=0x227)
        check(0x21e,'ff9746','j',target=0x7f)
        check(0x221,'112122','l32i','a2,a1,68')
        check(0x224,'900020','addx2','a0,a0,a2')
    check(0x212,'116737','bbci',target=0x227)
    check(0x215,'5f1092','l16ui','a9,a0,190')
    check(0x218,'c09a90','sub','a9,a10,a9')
    check(0x227,'5f50a2','s16i','a10,a0,190')
    # No external branch into overwritten interior.
    for pc,(_,mn,oper) in rows.items():
        if base+START<=pc<base+END: continue
        if not (mn.startswith('b') or mn in ('j','call0')): continue
        m=re.search(r'\b([0-9a-fA-F]{8})\s+<',oper)
        if m:
            dest=int(m[1],16)
            require(not (base+START<dest<base+0x227),'External branch into rewritten block at %x'%pc)
    return '\n'.join('%08x: %s %s %s'%(pc,*rows[pc]) for pc in sorted(rows) if base+START<=pc<base+END)

def patch_bytes(data,base):
    off=locate_elf(data,base+START,len(STOCK))
    require(data[off:off+len(STOCK)]==STOCK,'Stock SDK instruction fingerprint mismatch')
    result=data[:off]+PATCH+data[off+len(STOCK):]
    require(len(result)==len(data) and result[:off]==data[:off] and result[off+len(STOCK):]==data[off+len(STOCK):],'Unexpected ELF changes')
    return result,off

def verify_build_marker(data):
    require(b'M79Wpa-SoftAP v1' in data and b'305-m79-r1-wpa2' in data,'Not M79 R1 Verify build')

def prepare(a):
    core=Path(a.core); origelf=Path(a.elf); origbin=Path(a.bin); out=Path(a.out)
    require(not out.exists(),'Prepared directory already exists; move it before repeating')
    for name,h in SDK_HASHES.items():
        require(sha((core/'tools'/'sdk'/'lib'/'NONOSDK305'/name).read_bytes())==h,'SDK hash mismatch: '+name)
    data=origelf.read_bytes(); oldbin=origbin.read_bytes()
    nm=run([tool(a.tool_dir,'nm'),'-n','-S',origelf])
    syms=re.findall(r'^([0-9a-fA-F]+)\s+([0-9a-fA-F]+)\s+[Tt]\s+hostap_input\s*$',nm,re.M)
    require(len(syms)==1,'Expected unique sized hostap_input')
    base,size=map(lambda x:int(x,16),syms[0])
    require(0x40200000<=base<0x402ff000 and size==0x4bb,'Unexpected hostap_input layout')
    dis=run([tool(a.tool_dir,'objdump'),'-dwC',origelf])
    before=verify_dis(dis,base,False)
    verify_build_marker(data)
    revised,off=patch_bytes(data,base)
    boff=base+START-0x40200000
    require(oldbin[boff:boff+len(STOCK)]==STOCK,'Original bin mapping mismatch')
    tmp=Path(tempfile.mkdtemp(prefix='M73R2-',dir=str(out.parent)))
    try:
        elf=tmp/'M79-WPA-R1.elf'; binfile=tmp/'M79-WPA-R1.bin'; baseline=tmp/'stock-check.bin'
        elf.write_bytes(revised)
        after=verify_dis(run([tool(a.tool_dir,'objdump'),'-dwC',elf]),base,True)
        def elf2bin(source,dest):
            return run([sys.executable,'-I',core/'tools'/'elf2bin.py',
                        '--eboot',core/'bootloaders'/'eboot'/'eboot.elf','--app',source,
                        '--flash_mode','dio','--flash_freq','40','--flash_size','4M',
                        '--path',a.tool_dir,'--out',dest])
        log1=elf2bin(origelf,baseline)
        require(baseline.read_bytes()==oldbin,'Stock elf2bin round-trip differs from IDE Verify BIN')
        baseline.unlink()
        log2=elf2bin(elf,binfile)
        newbin=binfile.read_bytes()
        require(len(newbin)==len(oldbin) and newbin[boff:boff+len(PATCH)]==PATCH,'Patched BIN mapping/size mismatch')
        extra=[i for i,(old,new) in enumerate(zip(oldbin,newbin)) if old!=new and not boff<=i<boff+len(PATCH)]
        require(len(extra)<=32,'Unexpected widespread BIN changes beyond patch; possible image format mismatch')
        # Original linked files and stock libraries remain unchanged.
        require(origelf.read_bytes()==data and origbin.read_bytes()==oldbin,'Original build changed during preparation')
        info={'version':'M79-WPA-R1','hostap_input':hex(base),'elf_offset':hex(off),'bin_offset':hex(boff),
              'old_elf_sha256':sha(data),'old_bin_sha256':sha(oldbin),'elf_sha256':sha(revised),'bin_sha256':sha(newbin),
              'stock_roundtrip':'EXACT','extra_bin_changed_offsets':[hex(i) for i in extra],'patch_bytes':PATCH.hex(),'stock_bytes':STOCK.hex(),'sdk_sha256':SDK_HASHES}
        (tmp/'manifest.json').write_text(json.dumps(info,indent=2)+'\n',encoding='utf-8')
        (tmp/'patch-report.txt').write_text('M73R2 PATCH READY\n'+json.dumps(info,indent=2)+'\n\nSTOCK:\n'+before+'\n\nPATCHED:\n'+after+'\n\nELF2BIN STOCK:\n'+log1+'\nELF2BIN PATCHED:\n'+log2,encoding='utf-8')
        tmp.rename(out)
    except BaseException:
        shutil.rmtree(str(tmp),ignore_errors=True)
        raise
    print('M73R2 PATCH READY: '+str(out))
    print('BIN SHA256 '+info['bin_sha256'])

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    for arg in ('elf','bin','core','tool-dir','out'): parser.add_argument('--'+arg,required=True)
    try: prepare(parser.parse_args())
    except Exception as exc:
        print('M73R2 STOP: '+str(exc),file=sys.stderr)
        sys.exit(1)
