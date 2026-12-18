"""Build renamed 1.7.2 packs from the verified 1.7.0 release, preserving gameplay."""
from pathlib import Path
import hashlib
import json
import re
import zipfile

ROOT = Path(__file__).resolve().parents[1]
BASE_HASHES = {'ATS': '595e951559e152dba4db88c5dba6dec71cf8b50bdf5a753b1b5ede0d2cc10da3',
               'ETS2': 'cec6a09251fb9699bbaeb40110461554e47470a11602c42ec3f8a11960c408a5'}


def main():
    pins = []
    for game, expected in BASE_HASHES.items():
        source = ROOT / 'trailer_mods' / f'GT_Tanker_Combinations_{game}.scs'
        assert hashlib.sha256(source.read_bytes()).hexdigest() == expected, 'Use the published 1.7.0 baseline'
        with zipfile.ZipFile(source) as z:
            assert z.testzip() is None
            original = {n: z.read(n) for n in z.namelist()}
        files = dict(original)
        name = 'GT ' + ('ETS' if game == 'ETS2' else 'ATS') + ' Mods Pack'
        manifest = files['manifest.sii'].decode('utf-8-sig')
        manifest = re.sub(r'package_version\s*:\s*"[^"]+"', 'package_version: "1.7.2"', manifest)
        manifest = re.sub(r'display_name\s*:\s*"[^"]+"', f'display_name: "{name}"', manifest)
        manifest = re.sub(r'author\s*:\s*"[^"]+"', 'author: "Grumpyman"', manifest)
        files['manifest.sii'] = manifest.encode()
        description = re.search(r'description_file\s*:\s*"([^"]+)"', manifest)[1]
        files[description] = (name + '\n\n').encode() + files[description].replace(b'SCS Software assets; local additions by Grumpyman / Codex.', b'Mod pack by Grumpyman.')
        files['THIRD_PARTY_NOTICES.txt'] = (
            'This independent mod pack references SCS Software game and DLC resources and includes modified trailer resources.\n'
            'Original game resources are by SCS Software. The corresponding game and DLC are required.\n'
            'SplitHaul and these mod packs are not endorsed by SCS Software.\n'
            'Component credits and licences remain in splithaul_components/ and splithaul_physics/.\n'
        ).encode()
        path = ROOT / 'trailer_mods' / (name.replace(' ', '_') + '.scs')
        with zipfile.ZipFile(path, 'w', zipfile.ZIP_DEFLATED) as z:
            for entry, data in sorted(files.items()):
                info = zipfile.ZipInfo(entry, (2026, 12, 4, 0, 0, 0))
                info.compress_type = zipfile.ZIP_DEFLATED
                z.writestr(info, data)
        with zipfile.ZipFile(path) as z:
            assert z.testzip() is None
            assert set(z.namelist()) == set(original) | {'THIRD_PARTY_NOTICES.txt'}
            assert all(z.read(n) == data for n, data in original.items() if n not in ('manifest.sii', description))
        pins.append(dict(game=game.lower(), filename=path.name, version='1.7.2', sha256=hashlib.sha256(path.read_bytes()).hexdigest()))
        print(name + ': all gameplay definitions unchanged')
    (ROOT / 'installer/trailer_mods.json').write_text(json.dumps(pins, indent=2)+'\n')


if __name__ == '__main__':
    main()
