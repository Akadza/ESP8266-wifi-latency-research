#!/usr/bin/env python3
"""Create a private M79 copy; update only the hash of the explicitly configured sketch."""
import argparse,getpass,hashlib,re,shutil,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SRC=ROOT/'code/experimental-m79'
MANIFEST=ROOT/'code/m79-public.sha256'
ORIG_SKETCH_HASH=b'D9DD6EBB69D943E11B65853B1B87F138943C3306AB775494B23448790BA52895'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest().upper()
def check():
    expected={}
    for line in MANIFEST.read_text().splitlines():
        h,n=line.split('  ',1);expected[n]=h
    got={p.relative_to(SRC).as_posix():sha(p) for p in SRC.rglob('*') if p.is_file()}
    if expected!=got:raise ValueError('Public archival file set or hash mismatch; restore a clean checkout.')
def replace_exact(p,old,new,count):
    b=p.read_bytes()
    if b.count(old)!=count:raise ValueError('Unexpected template match count: '+p.name)
    p.write_bytes(b.replace(old,new))
def mac(s):
    if not re.fullmatch(r'(?:[0-9A-Fa-f]{2}[:-]){5}[0-9A-Fa-f]{2}',s):raise ValueError('Invalid MAC')
    a=s.replace('-',':').upper()
    if int(a[:2],16)&1 or a=='00:00:00:00:00:00':raise ValueError('Use an individual, nonzero MAC')
    return a
def prepare(dst,ssid,password,client,bssid):
    check(); dst=dst.resolve()
    if dst.exists() or dst==ROOT or ROOT in dst.parents:raise ValueError('Choose a new destination outside the repository.')
    if not re.fullmatch(r'[A-Za-z0-9_-]{1,32}',ssid) or ssid=='ESP8266-RESEARCH-PRIVATE':raise ValueError('Choose a new 1–32 character isolated SSID (letters, digits, underscore, hyphen).')
    if not re.fullmatch(r'[A-Za-z0-9_!@#%+=.-]{12,63}',password) or password=='REPLACE_WITH_PRIVATE_TEST_PASSWORD':raise ValueError('Use a new 12–63 character test-only password from the supported character set.')
    client=mac(client)
    bssid=mac(bssid) if bssid else None
    if client==bssid:raise ValueError('Client and AP identifiers cannot be identical.')
    if not dst.parent.is_dir():raise ValueError('Destination parent must exist.')
    with tempfile.TemporaryDirectory(dir=dst.parent,prefix='m79-local-') as td:
        d=Path(td)/'kit';shutil.copytree(SRC,d)
        p=d/'M68Wpa/M68Wpa.ino'
        replace_exact(p,b'ESP8266-RESEARCH-PRIVATE',ssid.encode(),1)
        replace_exact(p,b'REPLACE_WITH_PRIVATE_TEST_PASSWORD',password.encode(),1)
        new=sha(p).encode()
        # This is the only expected-source hash that is intentionally changed.
        for n in ('Install-M68Wpa-Wraps.ps1','Export-M68Wpa.ps1'):
            replace_exact(d/n,ORIG_SKETCH_HASH,new,1)
        run=d/'Run-M79R1.ps1'
        replace_exact(run,b'ESP8266-RESEARCH-PRIVATE',ssid.encode(),2)
        replace_exact(run,b'00:11:22:33:44:55',client.replace(':','-').encode(),1)
        if bssid:
            replace_exact(run,b"[string]$ApBssid='02:11:22:33:44:66'",b"[string]$ApBssid='"+bssid.lower().encode()+b"'",1)
        # Ensure all source hashes (including the reconfigured sketch) remain pinned.
        for n in ('Install-M68Wpa-Wraps.ps1','Export-M68Wpa.ps1'):
            for fn,h in re.findall(r"'([^']+\.(?:h|ino))'='([A-F0-9]{64})'",(d/n).read_text()):
                if sha(d/'M68Wpa'/fn)!=h:raise ValueError('Original source hash mismatch: '+fn)
        # Documentation retains example capture identifiers; use your observed BSSID.
        (d/'LOCAL-RESEARCH-BUILD.txt').write_text('Fresh local configuration; not bit-identical to archived M79. All SDK, linker, patch, runtime and flash verification gates remain mandatory. Supply -Adapter and actual -ApBssid explicitly.\n')
        d.rename(dst)
    print('Local kit created:',dst)
def main():
    ap=argparse.ArgumentParser();ap.add_argument('--destination',type=Path,required=True);ap.add_argument('--ssid',required=True);ap.add_argument('--client-mac',required=True);ap.add_argument('--ap-bssid',help='Optional known AP BSSID; otherwise supply -ApBssid to the runner after boot');a=ap.parse_args()
    p=getpass.getpass('New isolated bench WPA2 password: ')
    prepare(a.destination,a.ssid,p,a.client_mac,a.ap_bssid)
if __name__=='__main__':main()
