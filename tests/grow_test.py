"""Exercise the production C routine on disposable sparse GPT fixtures."""
import os, struct, subprocess, tempfile, zlib
from pathlib import Path
root = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as tmp:
    os.chdir(tmp)
    Path('run.c').write_text('''#include "grow.h"
int main(void) { return !henge_grow_clone(0); }
''')
    subprocess.run(['cc','-Wall','-Wextra','-Werror','-I',str(root/'ios/Henge/Native'),'run.c','-o','run'],check=True)
    for s in (512,4096):
        for bad in (False,True):
            n=64<<30
            last=n//s-1
            table=bytearray(16384)
            struct.pack_into('<16s16sQQ',table,0,b'partition',b'uuid',2048,last-100)
            def header(x,y,t):
                h=bytearray(s)
                struct.pack_into('<8sIIIIQQQQ16sQIII',h,0,b'EFI PART',65536,92,0,0,x,y,2+16384//s,last-16384//s-1,b'disk',t,128,128,zlib.crc32(table))
                struct.pack_into('<I',h,16,zlib.crc32(h[:92]))
                return h
            with open('clone','w+b',buffering=0) as f:
                f.truncate(n)
                def put(offset,data):
                    f.seek(offset)
                    f.write(data)
                def read(offset,size):
                    return os.pread(f.fileno(),size,offset)
                put(450,struct.pack('<B3xII',238,1,last))
                put(510,b'\x55\xaa')
                put(s,header(1,last,2))
                put(2*s,table)
                put(n-s-16384,table)
                put(n-s,header(last,1,last-16384//s))
                put(2048*s,b'keep this data')
                if bad: put(n-s-1,b'X')
                def run():
                    return subprocess.run(['./run'],stdin=f).returncode
                assert run()==int(bad)
                assert read(2048*s,14)==b'keep this data'
                assert os.fstat(f.fileno()).st_size==(n if bad else 2*n)
                if not bad:
                    for pos in (s,2*n-s):
                        h=bytearray(read(pos,92))
                        crc=struct.unpack_from('<I',h,16)[0]
                        h[16:20]=bytes(4)
                        assert zlib.crc32(h)==crc
                        assert read(struct.unpack_from('<Q',h,72)[0]*s,16384)==table
                        assert struct.unpack_from('<QQ',h,24)==((1,2*n//s-1) if pos==s else (2*n//s-1,1))
                    assert run()==1
                print(s,'corrupt mirror rejected' if bad else '64 -> 128 GiB, CRC, payload, repeat refusal OK')
