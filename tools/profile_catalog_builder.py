"""Build a private SplitHaul catalogue from one profile's saves and mounted mods.

Runs as a bundled helper, without requiring Python on drivers' PCs. Inputs are
read only. The caller validates the context again before installing the result.
"""
from pathlib import Path, PurePosixPath
from collections import defaultdict
import argparse
import json
import math
import os
import re
import struct
import subprocess
import sys
import tempfile
import time
from scs_catalog_archives import Archive, LIMIT

TOKEN=r'[a-z0-9_]+'
def label(value): return value.replace('_',' ').title()
def read_sii(path):
    path=Path(path)
    before=path.stat()
    if before.st_size>LIMIT: raise ValueError('Save file is too large')
    data=path.read_bytes()
    if data.startswith(b'\xef\xbb\xbf'): data=data[3:]
    if not data.startswith(b'SiiNunit'):
        base=Path(getattr(sys,'_MEIPASS',Path(__file__).parent/'catalog-build'))
        decoder=base/'CatalogSiiRead.exe'
        with tempfile.TemporaryDirectory(prefix='SplitHaul-read-') as folder:
            source=Path(folder)/'input.sii'; output=Path(folder)/'output.sii'
            source.write_bytes(data)
            p=subprocess.run([str(decoder),str(source),str(output)],capture_output=True,timeout=60,
                             creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
            if p.returncode or not output.exists(): raise ValueError('Cannot read this save format. Save the game again and retry.')
            data=output.read_bytes()
    after=path.stat()
    if (before.st_size,before.st_mtime_ns)!=(after.st_size,after.st_mtime_ns): raise ValueError('The game was saving. Retry the database build.')
    return data.decode('utf-8-sig')

def decode_definition(data):
    if data.startswith(b'3nK\x01'):
        seed=data[5]
        data=bytes(b^(((((i+seed)&255)<<2)^~((i+seed)&255))<<3 ^ ((i+seed)&255))&255 for i,b in enumerate(data[6:]))
    # Strip comments without stripping // inside quoted labels or paths.
    text=data.decode('utf-8-sig')
    return re.sub(r'"(?:\\.|[^"\\])*"|//[^\n]*|#[^\n]*',lambda m: m[0] if m[0].startswith('"') else '',text)

def match(pattern,text,default=''):
    found=re.search(pattern,text,re.M)
    return found[1] if found else default

def profile_string(text,key):
    # SII permits simple strings without quotes (e.g. profile_name: mitsfits).
    # Read a complete field, still rejecting duplicates and malformed values.
    clean=decode_definition(text.encode('utf-8'))
    values=re.findall(r'^[ \t]*'+re.escape(key)+r'[ \t]*:[ \t]*([^\r\n]*)',clean,re.M)
    if not values: return ''
    if len(values)!=1: raise ValueError('Ambiguous profile field: '+key)
    value=values[0].strip()
    if re.fullmatch(r'[a-zA-Z0-9_]+',value): return value
    if not re.fullmatch(r'"(?:[^"\\\r\n]|\\.)*"',value):
        raise ValueError('Cannot read profile field: '+key)
    raw=value[1:-1].encode('utf-8'); out=bytearray(); i=0
    while i<len(raw):
        if raw[i]!=92: out.append(raw[i]); i+=1; continue
        if raw[i:i+2]==b'\\x' and re.fullmatch(rb'[0-9a-fA-F]{2}',raw[i+2:i+4]):
            out.append(int(raw[i+2:i+4],16)); i+=4
        elif raw[i+1:i+2] in (b'"',b'\\'):
            out.append(raw[i+1]); i+=2
        else: raise ValueError('Invalid escape in profile field: '+key)
    return out.decode('utf-8')

def source_signature(path):
    p=Path(path); s=p.stat()
    return (s.st_size,s.st_mtime_ns)

def build(request):
    ctx=request['context']; game=request['game']; name=ctx['profile']; map_path=ctx['map']
    if game not in ('ats','ets2') or not re.fullmatch(r'/map/[a-zA-Z0-9_-]+\.mbd',map_path): raise ValueError('Map has not finished loading')
    home=Path(request['game_home']); profile_id=name.encode('utf-8').hex().upper()
    folders=[home/d/profile_id for d in ('profiles','steam_profiles') if (home/d/profile_id/'profile.sii').is_file()]
    if len(folders)!=1: raise ValueError('Cannot uniquely locate this profile. Enable local saves for it and retry.')
    folder=folders[0]; profile=read_sii(folder/'profile.sii')
    if profile_string(profile,'profile_name')!=name: raise ValueError('Profile identity changed. Reopen the profile and retry.')
    if profile_string(profile,'map_path')!=map_path: raise ValueError('Profile map changed. Save in the loaded map, then rebuild.')
    saves=list((folder/'save').glob('*/game.sii'))
    if not saves: raise ValueError('Save this profile in the game once, then rebuild its database.')
    latest=max(saves,key=lambda p:p.stat().st_mtime_ns); save=read_sii(latest)
    depots=set(re.findall(r'^company\s*:\s*company\.volatile\.('+TOKEN+r')\.('+TOKEN+r')\s*\{',save,re.M))
    if not depots: raise ValueError('No company depots found. Finish loading the map and save the game, then rebuild.')
    cities={city for _,city in depots}; companies={company for company,_ in depots}
    install=Path(request['game_install'])
    sources=[install/'def.scs']
    sources += [install/(dlc+'.scs') for dlc in ctx['dlcs']]
    # Actual mounts after the active-mod list follow profile active_mods order:
    # low priority first, highest priority last. Ignore earlier menu previews.
    sources += [Path(m['path']) for m in ctx['mods']]
    archives=[]; vfs={}; sectors={}; stamps={}
    module=PurePosixPath(map_path).stem
    def relevant(n):
        return bool(re.match(r'^def/(?:city|cargo|company)(?:/|[._])',n)) and n.endswith(('.sii','.sui'))
    try:
        # Map archives need only directory indexes; textures are never read.
        map_sources=[]
        if module in ('europe','usa') and (install/'base_map.scs').exists(): map_sources.append(install/'base_map.scs')
        for path in map_sources+sources:
            if not path.exists(): raise ValueError('Enabled game content is missing: '+str(path))
            stamps[str(path)]=source_signature(path)
            a=Archive(path); archives.append(a)
            for n in a.names('def'):
                if relevant(n): vfs[n]=a
            for n in a.names('map/'+module):
                if n.endswith('.base'): sectors[n]=a
        def expanded(n,stack=()):
            if n in stack or len(stack)>24: raise ValueError('Cyclic definition include: '+n)
            if n not in vfs: raise ValueError('Missing definition include: '+n)
            text=decode_definition(vfs[n].read(n))
            def include(m):
                ref=m[1]
                target=str(PurePosixPath(ref.lstrip('/')) if ref.startswith('/') else PurePosixPath(n).parent/ref)
                # Resolve dot segments for valid sibling includes, never disk paths.
                import posixpath
                target=posixpath.normpath(target)
                if not target.startswith('def/'): raise ValueError('Definition include outside def')
                return expanded(target,stack+(n,))
            return re.sub(r'@include\s*"([^"]+)"',include,text)
        city_names={}; countries={}; company_names={}; cargo={}; incoming=defaultdict(set); outgoing=defaultdict(set)
        # Registry files determine which cargo units are actually enabled.
        registries=[n for n in vfs if re.fullmatch(r'def/cargo(?:\.[^/]+)?\.sii',n)]
        if not registries: raise ValueError('No enabled cargo registry found')
        for n in registries:
            text=expanded(n)
            for m in re.finditer(r'\bcargo_data\s*:\s*cargo\.('+TOKEN+r')\s*\{([^}]*)\}',text,re.S):
                ident,body=m.groups()
                number=lambda key: float(match(r'\b'+key+r'\s*:\s*([0-9]+(?:\.[0-9]+)?)',body,'0'))
                raw=match(r'\bname\s*:\s*"([^"]+)"',body)
                cargo[ident]={'label':raw if raw and not raw.startswith('@@') else label(ident),'bodies':sorted(set(re.findall(r'\bbody_types\[\]\s*:\s*"?('+TOKEN+r')',body))),'unit_kg':number('mass'),'unit_m3':number('volume')}
        for n in vfs:
            if re.fullmatch(r'def/city/[^/]+\.(?:sui|sii)',n):
                text=expanded(n); ident=match(r'\bcity_data\s*:\s*city\.('+TOKEN+r')',text)
                if ident not in cities: continue
                country=match(r'\bcountry\s*:\s*"?('+TOKEN+r')',text); raw=match(r'\bcity_name\s*:\s*"([^"]+)"',text)
                city_names[ident]=(raw if raw and not raw.startswith('@@') else label(ident)) + (' ('+label(country)+')' if country else '')
                countries[ident]=country
            elif re.fullmatch(r'def/company/[^/]+\.(?:sui|sii)',n):
                text=expanded(n); ident=match(r'\bcompany_permanent\s*:\s*company\.permanent\.('+TOKEN+r')',text)
                if ident in companies:
                    raw=match(r'\bname\s*:\s*"([^"]+)"',text)
                    company_names[ident]=raw if raw and not raw.startswith('@@') else label(ident)
            else:
                m=re.fullmatch(r'def/company/('+TOKEN+r')/(in|out)/[^/]+\.sii',n)
                if m and m[1] in companies:
                    refs=set(re.findall(r'\bcargo\s*:\s*"?cargo\.('+TOKEN+r')',expanded(n)))
                    (incoming if m[2]=='in' else outgoing)[m[1]].update(refs & cargo.keys())
        missing=cities-city_names.keys()
        if missing: raise ValueError('Saved cities are missing from the enabled map: '+', '.join(sorted(missing)[:8])+'. Save the current map and rebuild.')
        locations=defaultdict(set)
        for company,city in depots:
            if incoming[company] or outgoing[company]: locations[city].add(company)
        if not locations or not any(outgoing.values()) or not any(incoming.values()): raise ValueError('No usable company/cargo routes found in the selected map')
        # Read known city markers, with the same bounded layout used by the
        # existing export_city_positions.py. Never borrow another map's points.
        alphabet='\0'+'0123456789abcdefghijklmnopqrstuvwxyz_'
        tokens={sum(alphabet.index(c)*38**i for i,c in enumerate(city)):city for city in cities if len(city)<=12}
        points={}
        for n,a in sectors.items():
            data=a.read(n)
            if len(data)<81 or not 825<=struct.unpack_from('<I',data)[0]<2000: continue
            pos=20
            while True:
                pos=data.find(b'\x0c\0\0\0',pos)
                if pos<0 or pos+81>len(data): break
                off=pos; pos+=4; token=struct.unpack_from('<Q',data,off+57)[0]
                if token not in tokens or data[off+52]&1: continue
                x=struct.unpack_from('<f',data,off+12)[0]; z=struct.unpack_from('<f',data,off+20)[0]
                width,height=struct.unpack_from('<ff',data,off+65); node=struct.unpack_from('<Q',data,off+73)[0]
                if not node or not all(math.isfinite(v) for v in (x,z,width,height)) or abs(x)>2e6 or abs(z)>2e6 or not (0<width<100000 and 0<height<100000): continue
                city=tokens[token]; area=width*height
                if city not in points or area>points[city][0]: points[city]=(area,[x,z])
        for path,stamp in stamps.items():
            if source_signature(path)!=stamp: raise ValueError('Enabled content changed during the build. Retry.')
        used=set().union(*incoming.values(),*outgoing.values()) & cargo.keys()
        return {'format':1,'game':game,'city_names':city_names,'city_countries':countries,'company_names':company_names,
                'cargo':{c:cargo[c] for c in sorted(used)},'locations':{c:sorted(v) for c,v in locations.items()},
                'incoming':{c:sorted(v) for c,v in incoming.items()},'outgoing':{c:sorted(v) for c,v in outgoing.items()},
                'depot_packages':{city+'.'+company:['base'] for city,values in locations.items() for company in values},
                'city_positions':{c:p[1] for c,p in points.items()},'source_context':ctx,'builder_format':1,
                'built_utc_ms':int(time.time()*1000),'save_file':str(latest),'save_modified':latest.stat().st_mtime,
                'counts':{'cities':len(locations),'depots':sum(map(len,locations.values())),'cargo':len(used),'positions':len(points)},
                'notes':['Save the game after changing maps, then rebuild.']+(['Some cities have no map coordinates; automatic routes only use cities with coordinates.'] if locations.keys()-points.keys() else [])}
    finally:
        for a in archives: a.close()

def main():
    parser=argparse.ArgumentParser();parser.add_argument('request');args=parser.parse_args()
    request_path=Path(args.request); request=json.loads(request_path.read_text(encoding='utf-8-sig'))
    output=Path(request['output'])
    try:
        if request.get('action') == 'prepare_mod_pack_rename':
            from mod_pack_migration import prepare
            response={'ok':True, **prepare(request, read_sii)}
        else:
            database=build(request); response={'ok':True,'database':database}
    except Exception as e:
        response={'ok':False,'error':str(e)}
    temporary=output.with_suffix('.partial');temporary.write_text(json.dumps(response,ensure_ascii=False),encoding='utf-8');os.replace(temporary,output)
    return 0 if response['ok'] else 1
if __name__=='__main__': sys.exit(main())
