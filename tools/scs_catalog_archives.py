"""Read only the definition/map subset of ZIP and HashFS v1/v2 archives.

CityHash port and HashFS layout: tools/vendor/scs-tools (MIT; Google CityHash
BSD notice in THIRD_PARTY_NOTICES.md). No archive files are extracted to disk.
"""
from pathlib import Path
import struct
import zipfile
import zlib

MASK = (1 << 64) - 1
K0, K1, K2, K3 = 0xc3a5c85c97cb3127, 0xb492b66fbe98f273, 0x9ae16a3b2f90404f, 0xc949d7c7509e6557
LIMIT = 128 * 1024 * 1024
def u(x): return x & MASK
def rot(x, n):
    x = u(x)
    return u((x >> n) | (x << (64 - n))) if n else x
def mix(x):
    x = u(x)
    return x ^ (x >> 47)
def h16(a, b):
    a = mix(u((u(a) ^ u(b)) * 0x9ddfea08eb382d69))
    b = mix(u((u(b) ^ a) * 0x9ddfea08eb382d69))
    return u(b * 0x9ddfea08eb382d69)
def cityhash(s):
    s = s.encode() if isinstance(s, str) else s
    n = len(s)
    f = lambda i: struct.unpack_from('<Q', s, i)[0]
    if n <= 16:
        if n > 8: return h16(f(0), rot(f(n-8)+n, n)) ^ f(n-8)
        if n >= 4: return h16(n+(struct.unpack_from('<I',s)[0]<<3), struct.unpack_from('<I',s,n-4)[0])
        if n: return u(mix(u((s[0]+(s[n//2]<<8))*K2) ^ u((n+(s[-1]<<2))*K3))*K2)
        return K2
    if n <= 32:
        a,b,c,d = u(f(0)*K1),f(8),u(f(n-8)*K2),u(f(n-16)*K0)
        return h16(rot(a-b,43)+rot(c,30)+d, a+rot(b^K3,20)-c+n)
    if n <= 64:
        z=f(24); a=u(f(0)+u((n+f(n-16))*K0)); b=rot(a+z,52); c=rot(a,37)
        a=u(a+f(8)); c=u(c+rot(a,7)); a=u(a+f(16)); vf=u(a+z); vs=u(b+rot(a,31)+c)
        a=u(f(16)+f(n-32)); z=f(n-8); b=rot(a+z,52); c=rot(a,37)
        a=u(a+f(n-24)); c=u(c+rot(a,7)); a=u(a+f(n-16)); wf=u(a+z); ws=u(b+rot(a,31)+c)
        return u(mix(u(mix(u((vf+ws)*K2+(wf+vs)*K0))*K0+vs))*K2)
    def weak(off,a,b):
        w,x,y,z=(f(off+i) for i in (0,8,16,24))
        a=u(a+w); b=rot(b+a+z,21); c=a; a=u(a+x+y); b=u(b+rot(a,44))
        return u(a+z),u(b+c)
    x=f(n-40); y=u(f(n-16)+f(n-56)); z=h16(f(n-48)+n,f(n-24))
    v=weak(n-64,n,z); w=weak(n-32,y+K1,x); x=u(x*K1+f(0))
    for off in range(0,(n-1)&~63,64):
        x=u(rot(x+y+v[0]+f(off+8),37)*K1); y=u(rot(y+v[1]+f(off+48),42)*K1)
        x ^= w[1]; y=u(y+v[0]+f(off+40)); z=u(rot(z+w[0],33)*K1)
        v=weak(off,v[1]*K1,x+w[0]); w=weak(off+32,z+w[1],y+f(off+16)); z,x=x,z
    return h16(h16(v[0],w[0])+mix(y)*K1+z,h16(v[1],w[1])+x)

def inflate(data, expected, raw=False):
    if not 0 <= expected <= LIMIT: raise ValueError('Archive entry exceeds size limit')
    d=zlib.decompressobj(-15 if raw else 15)
    result=d.decompress(data,expected+1)
    if not d.eof or d.unconsumed_tail or len(result)!=expected: raise ValueError('Invalid compressed entry length')
    return result

def safe_name(name):
    return name and not name.startswith(('/', '\\')) and '\\' not in name and ':' not in name and '..' not in name.split('/')

class Archive:
    def __init__(self,path):
        self.path=Path(path); self.zip=None; self.entries={}; self.version=0; self.salt=0
        if self.path.is_dir(): return
        self.f=self.path.open('rb'); self.size=self.path.stat().st_size
        head=self.f.read(52)
        if head[:4] != b'SCS#':
            self.zip=zipfile.ZipFile(self.path)
            self.entries={i.filename:i for i in self.zip.infolist() if not i.is_dir() and safe_name(i.filename)}
            return
        self.version,self.salt=struct.unpack_from('<HH',head,4)
        if head[8:12]!=b'CITY' or self.version not in (1,2) or self.salt: raise ValueError('Unsupported HashFS header')
        count=struct.unpack_from('<I',head,12)[0]
        if count>2000000: raise ValueError('Too many archive entries')
        if self.version==1:
            offset=struct.unpack_from('<I',head,16)[0]
            data=self.slice(offset,count*32)
            for h,off,flags,crc,size,zsize in struct.iter_unpack('<QQIIII',data): self.entries[h]=(off,zsize,size,0x10 if flags&2 else 0,bool(flags&1),crc)
        else:
            es,words,ms,eo,mo=struct.unpack_from('<IIIQQ',head,16)
            entries=inflate(self.slice(eo,es),count*16); meta=inflate(self.slice(mo,ms),words*4)
            for h,index,parts,flags in struct.iter_unpack('<QIHH',entries):
                for p in range(parts):
                    desc=struct.unpack_from('<I',meta,(index+p)*4)[0]
                    if (desc>>24)&0x80:
                        a,b,_,off=struct.unpack_from('<IIII',meta,(desc&0xffffff)*4)
                        self.entries[h]=(off*16,a&0xffffff,b&0xffffff,(a>>24)&0xf0,bool(flags&1),None)
    def close(self):
        if self.zip: self.zip.close()
        if hasattr(self,'f'): self.f.close()
    def slice(self,offset,size):
        if offset<0 or size<0 or size>LIMIT or offset+size>self.size: raise ValueError('Archive offset or size out of bounds')
        self.f.seek(offset); data=self.f.read(size)
        if len(data)!=size: raise ValueError('Truncated archive')
        return data
    def key(self,name): return cityhash((str(self.salt) if self.salt else '')+name)
    def read(self,name):
        if not safe_name(name): raise ValueError('Invalid archive path')
        if self.path.is_dir():
            p=self.path/name
            if not p.resolve().is_relative_to(self.path.resolve()): raise ValueError('Redirected mod file')
            if p.stat().st_size>LIMIT: raise ValueError('Mod file exceeds limit')
            return p.read_bytes()
        if self.zip:
            i=self.entries[name]
            if i.flag_bits&1: raise ValueError('Encrypted ZIP entry')
            h=self.slice(i.header_offset,30)
            # Some game-compatible ZIPs zero only the local signature. Use the
            # central directory sizes and verify the name, length and CRC.
            if h[:4] not in (b'PK\x03\x04',b'\0\0\0\0'): raise ValueError('Unsupported ZIP header')
            n,e=struct.unpack_from('<HH',h,26)
            local=self.slice(i.header_offset+30,n).decode('utf-8' if i.flag_bits&0x800 else 'cp437')
            if local!=name: raise ValueError('ZIP filename mismatch')
            data=self.slice(i.header_offset+30+n+e,i.compress_size)
            if i.compress_type==8: data=inflate(data,i.file_size,True)
            elif i.compress_type!=0: raise ValueError('Unsupported ZIP compression')
            if len(data)!=i.file_size or zlib.crc32(data)!=i.CRC: raise ValueError('ZIP checksum mismatch')
            return data
        off,zsize,size,codec,_,crc=self.entries[self.key(name)]
        data=self.slice(off,zsize)
        if codec==0x10: data=inflate(data,size)
        elif codec!=0: raise ValueError('Unsupported compression for definition/map data')
        if len(data)!=size or (crc is not None and zlib.crc32(data)!=crc): raise ValueError('HashFS size/checksum mismatch')
        return data
    def names(self,prefix):
        if self.path.is_dir():
            base=self.path/prefix
            if base.is_dir():
                for p in base.rglob('*'):
                    if p.is_file(): yield p.relative_to(self.path).as_posix()
            return
        if self.zip:
            yield from (n for n in self.entries if n.startswith(prefix+'/'))
            return
        seen=set()
        def walk(name):
            key=self.key(name)
            if key in seen or key not in self.entries: return
            seen.add(key)
            if len(seen)>200000: raise ValueError('Archive tree too large')
            if not self.entries[key][4]: yield name; return
            data=self.read(name)
            if self.version==1: children=[n.lstrip('*') for n in data.decode('utf-8').splitlines()]
            else:
                count=struct.unpack_from('<I',data)[0]
                if count>len(data)-4: raise ValueError('Invalid directory listing')
                pos=4+count; children=[]
                for length in data[4:4+count]:
                    children.append(data[pos:pos+length].decode('utf-8').lstrip('/')); pos+=length
                if pos!=len(data): raise ValueError('Invalid directory length')
            for child in children:
                if '/' in child or not safe_name(child): raise ValueError('Invalid child name')
                yield from walk(name+'/'+child)
        yield from walk(prefix)
