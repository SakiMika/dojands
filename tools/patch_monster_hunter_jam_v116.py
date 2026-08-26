#!/usr/bin/env python3
"""Monster Hunter JAM bytecode patch v129.

b.a(I)V is a full-screen 3D transition. v115 replaced opcode 0 with RETURN,
which also skipped the method's cleanup/present tail. That left old framebuffer
contents and J3D state alive, causing stacked frames.

v129 preserves the original method but replaces its first 5 bytes with:
    goto_w 1236
Offset 1236 is the original transition tail. It performs the final clear/present,
restores screenCenter=(120,200), clip=(0,64,240,236), and resets effect flags.
"""
import struct, zipfile, sys
from pathlib import Path

def cp_end_utf(data):
    pos=8; count=struct.unpack_from('>H',data,pos)[0]; pos+=2; utf={}; i=1
    while i<count:
        tag=data[pos]; pos+=1
        if tag==1:
            n=struct.unpack_from('>H',data,pos)[0]; pos+=2
            raw=bytes(data[pos:pos+n]); pos+=n; utf[i]=raw.decode('utf-8','replace')
        elif tag in (3,4): pos+=4
        elif tag in (5,6): pos+=8; i+=1
        elif tag in (7,8,16,19,20): pos+=2
        elif tag in (9,10,11,12,17,18): pos+=4
        elif tag==15: pos+=3
        else: raise RuntimeError('unknown constant-pool tag %d'%tag)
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
            ai=struct.unpack_from('>H',d,pos)[0]; pos+=2
            ln=struct.unpack_from('>I',d,pos)[0]; pos+=4
            if utf.get(ni)=='a' and utf.get(di)=='(I)V' and utf.get(ai)=='Code':
                # Code_attribute: max_stack(2), max_locals(2), code_length(4), code...
                code_len=struct.unpack_from('>I',d,pos+4)[0]
                code_start=pos+8
                if code_len < 1364: raise RuntimeError('unexpected b.a(I)V code length %d'%code_len)
                target=1236
                # goto_w branch offset is relative to opcode address.
                d[code_start]=0xC8
                struct.pack_into('>i',d,code_start+1,target)
                hits+=1
            pos+=ln
    if hits!=1: raise RuntimeError('b.a(I)V patch hits=%d'%hits)
    return bytes(d)

def main():
    jar=Path(sys.argv[1] if len(sys.argv)>1 else 'embedded/game.jar')
    out=jar.with_suffix('.v129.tmp')
    with zipfile.ZipFile(jar) as zin, zipfile.ZipFile(out,'w',compression=zipfile.ZIP_STORED) as zout:
        for info in zin.infolist():
            data=zin.read(info.filename)
            if info.filename=='b.class': data=patch(data)
            zi=zipfile.ZipInfo(info.filename,date_time=info.date_time); zi.compress_type=zipfile.ZIP_STORED
            zi.external_attr=info.external_attr; zi.internal_attr=info.internal_attr
            zi.extra=info.extra; zi.comment=info.comment
            zout.writestr(zi,data)
    out.replace(jar)
    print('patched',jar)
if __name__=='__main__': main()
