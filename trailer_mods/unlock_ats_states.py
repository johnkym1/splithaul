"""Remove garage-state restrictions from the pinned ATS 1.7.2 pack.

Read current installed stock/DLC definitions, retaining DLC-specific mount
folders. Preserve all existing gameplay resources and dealer entries. This
only builds the distribution package; it does not edit profiles or game files.
"""
from pathlib import Path
import argparse
import hashlib
import json
import re
import shutil
import sys
import zipfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'tools'))
from scs_catalog_archives import Archive

BASE_HASH = '793f88a058cd91b0a78332d388758289b833ebbff8efa02cc27b9c90c49668d5'
COUNTRY = re.compile(rb'(?m)^[ \t]*country_validity(?:\[\d*\])?[ \t]*:[^\r\n]*(?:\r?\n|$)')

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def clear_countries(data):
    cleared = COUNTRY.sub(b'', data)
    if re.search(rb'\bcountry_validity\b', cleared):
        raise ValueError('Unrecognized country_validity syntax; inspect before packaging')
    return cleared

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--game-dir', type=Path, default=Path(r'C:\Program Files (x86)\Steam\steamapps\common\American Truck Simulator'))
    args = parser.parse_args()
    work = ROOT/'trailer_mods/research/ats-state-unlock-20261218'
    work.mkdir(parents=True, exist_ok=True)
    path = ROOT/'trailer_mods/GT_ATS_Mods_Pack.scs'
    pins_path = ROOT/'installer/trailer_mods.json'
    pins = json.loads(pins_path.read_text(encoding='utf-8-sig'))
    pin = next(p for p in pins if p['game']=='ats')
    assert pin['version']=='1.7.2' and pin['sha256']==BASE_HASH and sha(path)==BASE_HASH, 'Requires the unchanged published ATS 1.7.2 baseline'
    backup = work/'GT_ATS_Mods_Pack-1.7.2.scs'
    if not backup.exists():
        shutil.copy2(path, backup)
    assert sha(backup)==BASE_HASH, 'Baseline backup mismatch'
    shutil.copy2(pins_path, work/'pins-before.json')
    with zipfile.ZipFile(path) as z:
        assert z.testzip() is None
        original = {n:z.read(n) for n in z.namelist()}
        assert len(original)==len(z.infolist()), 'Duplicate ZIP paths'
    files = dict(original)
    records = []
    seen = {}
    for source in [args.game_dir/'def.scs', *sorted(args.game_dir.glob('dlc_*.scs'))]:
        archive = Archive(source)
        try:
            for name in archive.names('def/vehicle/trailer_defs'):
                if not name.endswith(('.sii','.sui')):
                    continue
                data = archive.read(name)
                if name in seen:
                    assert seen[name]==data, 'Conflicting installed definitions: '+name
                    continue
                seen[name] = data
                if b'country_validity' not in data:
                    continue
                mount = 'base' if source.name=='def.scs' else source.stem
                target = mount+'/'+name
                assert target not in files, 'Existing override requires explicit review: '+target
                assert 'base/'+name not in original, 'Existing base override requires review: '+name
                cleared = clear_countries(data)
                assert cleared != data
                # Everything except complete restriction lines is preserved.
                assert cleared==b''.join(line for line in data.splitlines(keepends=True) if not COUNTRY.fullmatch(line))
                files[target] = cleared
                chain = re.search(rb'chain_type\s*:\s*"?(\w+)', data)
                records.append(dict(path=target,source=source.name,chain=chain[1].decode(),source_sha256=hashlib.sha256(data).hexdigest()))
        finally:
            archive.close()
    assert len(seen)==562 and len(records)==140, 'Game definition inventory changed; review coverage before building'
    for name in ('scs.box.triple_p.insulated.sii','scs.flatbed.rm_double.curtain.sii','scs.flatbed.rm_double_p.curtain.sii'):
        assert any(r['path'].endswith('/'+name) for r in records), 'Screenshot combination missing: '+name
    assert not any(b'country_validity' in data for name,data in files.items() if '/trailer_defs/' in name), 'Restriction remains in the pack'
    manifest = re.sub(rb'package_version\s*:\s*"[^"]+"', b'package_version: "1.7.3"', original['manifest.sii'])
    assert b'display_name: "GT ATS Mods Pack"' in manifest
    files['manifest.sii'] = manifest
    files['mod_description.txt'] += b'\n1.7.3: removes garage-state restrictions from all 140 restricted standard ATS and installed DLC trailer definitions, including singles, B-doubles, Rocky Mountain doubles, Turnpike doubles and triples. Existing GT road trains remain unrestricted. Includes Insulated Triple and Sliding Tarp R.M. Double. DLC ownership is still required; this does not unlock map DLC. Trailer parts, loads and dealer entries are preserved.\n'
    assert set(original)<=set(files)
    for name,data in original.items():
        if name not in ('manifest.sii','mod_description.txt'):
            assert files[name]==data, 'Existing resource changed: '+name
    stage = path.with_suffix('.state-unlock.tmp')
    with zipfile.ZipFile(stage,'w',zipfile.ZIP_DEFLATED) as z:
        for name,data in sorted(files.items()):
            info=zipfile.ZipInfo(name,(2026,12,18,0,0,0))
            info.compress_type=zipfile.ZIP_DEFLATED
            z.writestr(info,data)
    with zipfile.ZipFile(stage) as z:
        assert z.testzip() is None and len(z.infolist())==len(files)
        assert all(z.read(n)==d for n,d in files.items())
    assert sha(path)==BASE_HASH, 'Distribution source changed during build'
    stage.replace(path)
    pin.update(version='1.7.3',sha256=sha(path))
    pins_path.write_text(json.dumps(pins,indent=2)+'\n',encoding='utf-8')
    report=dict(version='1.7.3',sha256=pin['sha256'],stock_definitions=len(seen),overrides=records,
                counts={c:sum(r['chain']==c for r in records) for c in sorted({r['chain'] for r in records})},
                original_resources_preserved=len(original)-2,dealer_entries_unchanged=True,
                dlc_mounts_preserved=True,in_game_purchase_tested=False,installed=False)
    (work/'verification.json').write_text(json.dumps(report,indent=2)+'\n')
    print(f'PASS: {len(records)} state restrictions removed; {len(original)-2} existing resources preserved; ZIP entries and DLC mounts verified.')
    print(json.dumps(report['counts']))

if __name__=='__main__':
    main()
