#!/usr/bin/env python3
"""Direct JAM bytecode patch for Monster Hunter i.

The original game method b.a(int) is a full-screen 3D transition/effect renderer.
On the DS port it switches the J3D context to center=(120,160), clip=240x320 and
repeatedly renders an off-screen transition.  The main gameplay renderer uses
center=(120,200), clip=(0,64,240,236).  v129 disables only that transition method
at the bytecode level by replacing its first opcode with RETURN.
"""
import struct, zipfile, sys
from pathlib import Path

def cp_end_utf(data):
    pos=8; count=struct.unpack_from('>H',data,pos)[0]; pos+=2; utf={}; i=1
    while i<count:
        tag=data[pos]; pos+=1
        if tag==1:
            n=struct.unpack_from('>H',data,pos)[0]; pos+=2; raw=bytes(data[pos:pos+n]); pos+=n
            utf[i]=raw.decode('utf-8','replace')
        elif tag in (3,4): pos+=4
        elif tag in (5,6): pos+=8; i+=1
        elif tag in (7,8,16,19,20): pos+=2
        elif tag in (9,10,11,12,17,18): pos+=4
        elif tag==15: pos+=3
        else: raise RuntimeError('unknown constant-pool tag %d' % tag)
        i+=1
    return pos,utf

def patch(cls):
    d=bytearray(cls); pos,utf=cp_end_utf(d); pos+=6
    n=struct.unpack_from('>H',d,pos)[0]; pos+=2+2*n
    fields=struct.unpack_from('>H',d,pos)[0]; pos+=2
    for _ in range(fields):
        pos+=6; ac=struct.unpack_from('>H',d,pos)[0]; pos+=2
        for __ in range(ac):
            pos+=2; ln=struct.unpack_from('>I',d,pos)[0]; pos+=4+ln
    methods=struct.unpack_from('>H',d,pos)[0]; pos+=2; hits=0
    for _ in range(methods):
        access,ni,di,ac=struct.unpack_from('>HHHH',d,pos); pos+=8
        for __ in range(ac):
            ai=struct.unpack_from('>H',d,pos)[0]; pos+=2; ln=struct.unpack_from('>I',d,pos)[0]; pos+=4
            if utf.get(ni)=='a' and utf.get(di)=='(I)V' and utf.get(ai)=='Code':
                d[pos+8]=0xB1; hits+=1
            pos+=ln
    if hits!=1: raise RuntimeError('b.a(I)V patch hits=%d' % hits)
    return bytes(d)

def main():
    jar=Path(sys.argv[1] if len(sys.argv)>1 else 'embedded/game.jar')
    out=jar.with_suffix('.v129.tmp')
    with zipfile.ZipFile(jar) as zin, zipfile.ZipFile(out,'w',compression=zipfile.ZIP_STORED) as zout:
        for i in zin.infolist():
            data=zin.read(i.filename)
            if i.filename=='b.class': data=patch(data)
            zi=zipfile.ZipInfo(i.filename,date_time=i.date_time); zi.compress_type=zipfile.ZIP_STORED
            zout.writestr(zi,data)
    out.replace(jar)
    print('patched',jar)
if __name__=='__main__': main()
