"""Verify pack upgrades on isolated local/cloud profiles, including rollback."""
from pathlib import Path
import json
import shutil
import subprocess
import time
import uuid
from mod_pack_migration import rename_references
from traffic_test_support import run_helper

ROOT = Path(__file__).resolve().parents[1]
RUN = ROOT / 'research' / ('pack-migration-tests-' + uuid.uuid4().hex)
HELPER = ROOT / 'tools/HeavyCargoTraffic.ps1'


def call(action, game, home, *args, ok=True):
    result = run_helper(RUN, HELPER, action, game, home, args)
    assert (result.returncode == 0) == ok, result.stdout + result.stderr
    return json.loads(result.stdout)


def main():
    RUN.mkdir()
    for game in ('ATS', 'ETS2'):
        home = RUN / game
        (home / 'mod').mkdir(parents=True)
        (home / 'config.cfg').write_text('game home')
        old = 'GT_Tanker_Combinations_' + game
        new = 'GT_' + ('ETS' if game == 'ETS2' else 'ATS') + '_Mods_Pack'
        source = ROOT / 'trailer_mods' / (new + '.scs')
        # The prior published binary is retained locally for migration testing.
        previous = ROOT / 'trailer_mods' / (old + '.scs')
        shutil.copy2(previous, home / 'mod' / previous.name)
        original = {}
        refs = []
        for kind in ('profiles', 'steam_profiles'):
            profile = home / kind / '4149'
            (profile / 'save/autosave').mkdir(parents=True)
            (profile / 'config.cfg').write_text('uset g_truck_stability "0.32"\nuset g_suspension_stiffness "0.76"\n')
            (profile / 'config_local.cfg').write_text('uset g_brake_intensity "0.9"\n')
            text = 'SiiNunit\n{\nprofile : _nameless.1 {\n active_mods: 3\n active_mods[0]: "before|Unrelated"\n active_mods[1]: "'+old+'|Old display"\n active_mods[2]: "after|Unrelated"\n profile_name: "AI"\n}\n}\n'
            (profile / 'profile.sii').write_text(text)
            info = 'SiiNunit\n{\nsave_container : _nameless.2 {\n dependencies: 2\n dependencies[0]: "mod|'+old+'|Old display"\n dependencies[1]: "dlc|unrelated|DLC"\n}\n}\n'
            (profile / 'save/autosave/info.sii').write_text(info)
            (profile / 'save/autosave/game.sii').write_bytes(b'owned truck wheel trailer accessory paths must stay untouched')
            refs.extend([profile / 'profile.sii', profile / 'save/autosave/info.sii'])
            for path in profile.rglob('*'):
                if path.is_file():
                    original[path] = path.read_bytes()
        call('Physics', game, home, '-State', 'On')
        call('Set', game, home, '-State', 'On')
        call('Traffic', game, home, '-Traffic', 'Light')
        state = home / 'mod-backups/DispatchCompanion/physics-state.json'
        restore = json.loads(state.read_text())
        before = {p: p.read_bytes() for p in [home / 'mod' / previous.name, state, *original]}

        # Force failure after package and first profile reference replacements.
        locked = refs[-1]
        ready = RUN / (game + '-ready')
        script = RUN / (game + '-lock.ps1')
        script.write_text("param($Path,$Ready)\n$s=[IO.File]::Open($Path,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)\ntry{[IO.File]::WriteAllText($Ready,'ready');Start-Sleep 60}finally{$s.Dispose()}\n")
        proc = subprocess.Popen(['powershell', '-NoProfile', '-File', str(script), str(locked), str(ready)], creationflags=subprocess.CREATE_NO_WINDOW)
        try:
            deadline = time.monotonic() + 15
            while not ready.exists() and time.monotonic() < deadline:
                time.sleep(.1)
            assert ready.exists()
            call('Install', game, home, '-Source', source, ok=False)
            assert all(p.read_bytes() == data for p, data in before.items()), 'Failed upgrade did not roll back'
            assert not (home / 'mod' / source.name).exists()
        finally:
            proc.terminate(); proc.wait()

        call('Install', game, home, '-Source', source)
        assert not (home / 'mod' / previous.name).exists()
        assert (home / 'mod' / source.name).exists()
        inspected = call('Inspect', game, home)
        assert inspected['physics_enabled'] and inspected['enabled'] and inspected['traffic_level'] == 'Light'
        assert json.loads(state.read_text()) == restore
        for path in refs:
            assert old not in path.read_text() and new in path.read_text()
            assert any(p.read_bytes() == original[path] for p in (home / 'mod-backups/DispatchCompanion').glob(path.name + '.*.bak'))
        call('Physics', game, home, '-State', 'Off')
        for path, data in original.items():
            if path not in refs:
                assert path.read_bytes() == data, path
        unchanged = {p: p.read_bytes() for p in refs}
        call('Install', game, home, '-Source', source)
        assert all(p.read_bytes() == data for p, data in unchanged.items())
        # Ambiguous installed packs are rejected, rather than choosing settings.
        shutil.copy2(previous, home / 'mod' / previous.name)
        before_new = (home / 'mod' / source.name).read_bytes()
        call('Install', game, home, '-Source', source, ok=False)
        assert (home / 'mod' / source.name).read_bytes() == before_new
        assert (home / 'mod' / previous.name).read_bytes() == previous.read_bytes()
        assert not list(home.rglob('*.tmp'))

    # Exact identifier matching; a similarly named independent mod is unchanged.
    sample = ' active_mods: 1\n active_mods[0]: "GT_Tanker_Combinations_ATS_extra|Other"\n'
    assert rename_references(sample, 'ATS', 'active_mods') == sample
    duplicate = ' active_mods: 2\n active_mods[0]: "GT_Tanker_Combinations_ATS|Old"\n active_mods[1]: "GT_ATS_Mods_Pack|New"\n'
    try:
        rename_references(duplicate, 'ATS', 'active_mods')
        raise AssertionError('Ambiguous mod list accepted')
    except ValueError:
        pass
    print('PASS: ATS and ETS2 rename, mod order, save dependencies, physics restore, idempotence, conflict guard and transaction rollback:', RUN)


if __name__ == '__main__':
    main()
