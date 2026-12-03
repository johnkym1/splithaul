"""Exercise the production helper on isolated homes, including running-game guards."""
from pathlib import Path
import zipfile
import json
import subprocess
import shutil
import hashlib
import uuid
import time
import os
from traffic_test_support import run_helper

ROOT = Path(__file__).resolve().parents[1]
RUN = ROOT / 'research' / ('heavy-traffic-tests-' + uuid.uuid4().hex)
HELPER = ROOT / 'tools/HeavyCargoTraffic.ps1'


def call(action, game, home, *args, ok=True):
    result = run_helper(RUN,HELPER,action,game,home,args)
    assert (result.returncode == 0) == ok, result.stdout + result.stderr
    return json.loads(result.stdout)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    RUN.mkdir()
    for game in ['ATS', 'ETS2']:
        home = RUN / game
        (home/'mod').mkdir(parents=True)
        (home/'config.cfg').write_text('fixture')
        target = home/'mod'/f'GT_{"ETS" if game == "ETS2" else "ATS"}_Mods_Pack.scs'
        source = ROOT/'trailer_mods'/target.name
        state = call('Install', game, home, '-Source', source)
        assert not state['enabled'] and digest(target) == digest(source)
        call('Set', game, home, '-State', 'On')
        with zipfile.ZipFile(source) as a, zipfile.ZipFile(target) as b:
            changed = {n for n in a.namelist() if a.read(n) != b.read(n)}
            assert changed == {'splithaul_heavy_cargo.json', f'dlc_heavy_cargo/def/vehicle/traffic_storage_trailer_semi.gt_hc_{game.lower()}.sii'}, changed
        assert call('Inspect', game, home)['enabled']
        call('Install', game, home, '-Source', source)
        assert call('Inspect', game, home)['enabled']
        call('Set', game, home, '-State', 'Off')
        assert not call('Inspect', game, home)['enabled']
        call('Install', game, home, '-Source', source)
        assert not call('Inspect', game, home)['enabled']
        migration = RUN/(game+'-legacy')
        (migration/'mod').mkdir(parents=True)
        (migration/'config.cfg').write_text('fixture')
        old = ROOT/'trailer_mods/research/heavy-traffic-sources'/f'GT_Heavy_Cargo_Traffic_{game}.scs'
        legacy = migration/'mod'/old.name
        shutil.copy2(old, legacy)
        assert call('Install', game, migration, '-Source', source)['enabled']
        with zipfile.ZipFile(legacy) as z:
            assert not any(n.startswith('def/') for n in z.namelist())
        call('Set', game, migration, '-State', 'Off')
        assert not call('Inspect', game, migration)['enabled']
        assert list((migration/'mod-backups/DispatchCompanion').glob(old.name+'.*.bak'))
        # Invalid package must fail without replacing the existing target.
        broken = RUN/(game+'-broken.scs')
        broken.write_bytes(b'not a zip')
        before = digest(target)
        call('Install', game, home, '-Source', broken, ok=False)
        assert digest(target) == before
        # Use a harmless sleeper named as the real game: production process detection.
        cs = RUN/'sleeper.cs'
        cs.write_text('class Sleeper { static void Main() { System.Threading.Thread.Sleep(60000); } }')
        fake = RUN/('amtrucks.exe' if game == 'ATS' else 'eurotrucks2.exe')
        subprocess.run([r'C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe', '/nologo', '/target:winexe', '/out:'+str(fake), str(cs)], check=True)
        process = subprocess.Popen([str(fake)], creationflags=subprocess.CREATE_NO_WINDOW)
        try:
            time.sleep(0.2)
            denied = call('Set', game, home, '-State', 'On', ok=False)
            assert 'Close '+game in denied['error']
            call('Install', game, home, '-Source', source, ok=False)
            assert digest(target) == before
        finally:
            process.terminate()
            process.wait()
        assert not list((home/'mod').glob('*.tmp'))
        print(game, 'PASS: fresh off, exact base preservation, toggle, upgrade retention, standalone migration, corruption rejection, running-game guards', flush=True)
    print('Real game/profile files untouched. Evidence:', RUN)


if __name__ == '__main__':
    main()
