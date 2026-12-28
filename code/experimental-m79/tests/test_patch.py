import os, sys, unittest, struct, random
sys.path.insert(0, os.path.dirname(os.path.dirname(__file__)))
import M73R2Patch as p

BASE=0x40201010
def fixture():
    # Synthetic ELF, not target evidence. Two sections plus names section.
    data=bytearray(0x700)
    data[:7]=b'\x7fELF\x01\x01\x01'
    struct.pack_into('<HH',data,16,2,94)
    struct.pack_into('<I',data,32,0x500)
    struct.pack_into('<HHH',data,46,40,3,2)
    names=b'\0.irom0.text\0.shstrtab\0'
    data[0x580:0x580+len(names)]=names
    struct.pack_into('<10I',data,0x528,1,1,6,BASE,0x100,0x400,0,0,4,0)
    struct.pack_into('<10I',data,0x550,13,3,0,0,0x580,len(names),0,0,1,0)
    off=0x100+p.START
    data[off:off+len(p.STOCK)]=p.STOCK
    return bytes(data),off

class Patch(unittest.TestCase):
    def test_build_marker(self):
        p.verify_build_marker(b"\0M79Wpa-SoftAP v1\0" + b"305-m79-r1-wpa2\0")
        for data in (b"M73Wpa-SoftAP v2", b"M75Wpa-SoftAP v2\0"+b"305-m75-r2-wpa2", b"M75Wpa-SoftAP v1\0" + b"305-m75-r1-wpa2", b"M76Wpa-SoftAP v1", b"305-m76-r1-wpa2", b"M77Wpa-SoftAP v1\0"+b"305-m77-r1-wpa2"):
            with self.assertRaises(RuntimeError):p.verify_build_marker(data)

    def test_wrap(self):
        for prev, cur, expected in [(0xfff0,0,True),(0xfff0,0x10,True),(0,0xfff0,False),(0x10,0x10,False),(0,0x8000,False),(0x100,0x110,True)]:
            self.assertEqual(p.emulate_compare(cur,prev),expected,(hex(prev),hex(cur)))
    def test_every_delta_and_multiple_bases(self):
        for prev in (0,1,0x10,0x7fff,0x8000,0xfff0,0xffff):
            for d in range(65536):
                self.assertEqual(p.emulate_compare((prev+d)&65535,prev),0<d<32768)
    def test_size_and_branch(self):
        self.assertEqual(len(p.STOCK),0x22a-0x205)
        self.assertEqual(len(p.PATCH),len(p.STOCK))
        def word(off,n=3): return int.from_bytes(p.PATCH[off-p.START:off-p.START+n],'little')
        # narrow beqz and bgei displacement PC+4; j signed imm18.
        self.assertEqual(word(0x20d,2),0x669c)
        self.assertEqual(0x21e+4+(word(0x21e)>>16),0x227)
        j=word(0x221)>>6
        if j&0x20000:j-=0x40000
        self.assertEqual(0x221+4+j,0x7f)
        self.assertEqual(word(0x21b),0x119900)
        self.assertEqual(p.PATCH[-3:],p.STOCK[-3:])
    def test_elf_mapping(self):
        old,off=fixture()
        new,o=p.patch_bytes(old,BASE)
        self.assertEqual(o,off)
        self.assertEqual(new[off:off+len(p.PATCH)],p.PATCH)
        self.assertEqual(new[:off],old[:off])
        self.assertEqual(new[off+len(p.PATCH):],old[off+len(p.PATCH):])
        with self.assertRaises(RuntimeError):p.patch_bytes(new,BASE)
        with self.assertRaises(RuntimeError):p.patch_bytes(old,BASE+1)
        broken=bytearray(old);broken[off]^=1
        with self.assertRaises(RuntimeError):p.patch_bytes(broken,BASE)
        broken=bytearray(old);broken[18]=0
        with self.assertRaises(RuntimeError):p.patch_bytes(broken,BASE)
        with self.assertRaises(RuntimeError):p.patch_bytes(old[:300],BASE)
if __name__=='__main__': unittest.main()
