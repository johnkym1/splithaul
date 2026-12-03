"""Exercise both next-launch presets on isolated profiles and packages."""
from pathlib import Path
import hashlib
import json
import os
import shutil
import subprocess
import time
import uuid
import zipfile
from traffic_test_support import run_helper

ROOT=Path(__file__).resolve().parents[1]
RUN=ROOT/'research'/('physics-nextboot-tests-'+uuid.uuid4().hex)
HELPER=ROOT/'tools/HeavyCargoTraffic.ps1'

def call(action,game,home,*args,ok=True):
    result=run_helper(RUN,HELPER,action,game,home,args)
    assert (result.returncode==0)==ok,result.stdout+result.stderr
    return json.loads(result.stdout)

def digest(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def entries(path):
    with zipfile.ZipFile(path) as z:
        assert z.testzip() is None
        return {n:z.read(n) for n in z.namelist()}

def main():
    RUN.mkdir()
    for game in ['ATS','ETS2']:
        home=RUN/game
        home.mkdir();(home/'config.cfg').write_text('global untouched\n')
        profiles=[];original={}
        for kind,profile in [('profiles','4149'),('steam_profiles','4242')]:
            p=home/kind/profile;p.mkdir(parents=True);profiles.append(p)
            (p/'config.cfg').write_bytes(b'uset unrelated "keep me"\r\nuset g_truck_stability "0.27"\r\nuset g_suspension_stiffness "0.67"\r\nuset g_cabin_suspension_stiffness "-0.2"\r\n')
            (p/'config_local.cfg').write_bytes(b'uset other "unchanged"\nuset g_brake_intensity "1.234"\n')
            (p/'save').mkdir();(p/'save/game.sii').write_bytes(b'NEVER TOUCH SAVE')
            for path in p.rglob('*'):
                if path.is_file():original[path]=path.read_bytes()
        source=ROOT/'trailer_mods'/f'GT_{"ETS" if game == "ETS2" else "ATS"}_Mods_Pack.scs'
        target=home/'mod'/source.name
        call('Install',game,home,'-Source',source)
        assert digest(target)==digest(source)
        assert not call('Inspect',game,home)['physics_enabled']
        baseline=entries(target)
        enabled=call('Physics',game,home,'-State','On')
        assert enabled['physics_enabled'] and enabled['next_launch']
        active=entries(target)
        assert set(active)-set(baseline)=={'base/def/vehicle/physics.sii'}
        assert active['base/def/vehicle/physics.sii']==baseline['splithaul_physics/elisium/physics.sii']
        assert {n for n in baseline if active[n]!=baseline[n]}=={'splithaul_physics.json'}
        settings=json.loads(active['splithaul_physics.json'])['settings']
        for p in profiles:
            for file,values in settings.items():
                text=(p/file).read_text()
                for key,value in values.items():assert f'uset {key} "{value}"' in text
            assert (p/'save/game.sii').read_bytes()==b'NEVER TOUCH SAVE'
        state=home/'mod-backups/DispatchCompanion/physics-state.json'
        saved=json.loads(state.read_text())
        call('Physics',game,home,'-State','On')
        assert json.loads(state.read_text())==saved,'Repeated On lost baseline'
        call('Set',game,home,'-State','On')
        call('Traffic',game,home,'-Traffic','Light')
        call('Install',game,home,'-Source',source)
        inspected=call('Inspect',game,home)
        assert inspected['physics_enabled'] and inspected['enabled'] and inspected['traffic_level']=='Light'
        assert json.loads(state.read_text())==saved,'Upgrade lost baseline'
        # Manual changes after enabling must survive disabling.
        changed=profiles[0]/'config.cfg'
        changed.write_text(changed.read_text().replace('uset g_truck_stability "0.15"','uset g_truck_stability "0.22"'))
        call('Physics',game,home,'-State','Off')
        assert not call('Inspect',game,home)['physics_enabled']
        assert 'base/def/vehicle/physics.sii' not in entries(target)
        assert 'uset g_truck_stability "0.22"' in changed.read_text()
        for path,data in original.items():
            if path!=changed:assert path.read_bytes()==data,path
        assert 'uset g_suspension_stiffness "0.67"' in changed.read_text()
        assert 'uset g_cabin_suspension_stiffness "-0.2"' in changed.read_text()
        assert not json.loads(state.read_text())['files']
        # Force a late transaction failure: read-lock the state destination so
        # package/config replacements succeed first, then verify full rollback.
        before={p:p.read_bytes() for p in [target,state,*original.keys()]}
        ready=RUN/(game+'-locked')
        lock_script=RUN/(game+'-lock.ps1')
        lock_script.write_text('param($Path,$Ready)\n$s=[IO.File]::Open($Path,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)\ntry {[IO.File]::WriteAllText($Ready,"ready"); Start-Sleep -Seconds 45} finally {$s.Dispose()}\n')
        lock=subprocess.Popen(['powershell','-NoProfile','-File',str(lock_script),str(state),str(ready)],creationflags=subprocess.CREATE_NO_WINDOW)
        try:
            for _ in range(100):
                if ready.exists():break
                time.sleep(.05)
            assert ready.exists()
            call('Physics',game,home,'-State','On',ok=False)
        finally:
            lock.terminate();lock.wait()
        for path,data in before.items():assert path.read_bytes()==data,('rollback',path)
        # Corrupt preset must reject without changing profiles or archive.
        corrupted=entries(target);corrupted['splithaul_physics/elisium/physics.sii']=b'corrupt'
        with zipfile.ZipFile(target,'w',zipfile.ZIP_DEFLATED) as z:
            for name,data in corrupted.items():z.writestr(name,data)
        broken=digest(target)
        call('Physics',game,home,'-State','On',ok=False)
        assert digest(target)==broken
        target.write_bytes(before[target])
        # A running-game guard is tested with a harmless fixture process.
        cs=RUN/'sleeper.cs';cs.write_text('class Sleeper { static void Main() { System.Threading.Thread.Sleep(60000); } }')
        fake=RUN/('amtrucks.exe' if game=='ATS' else 'eurotrucks2.exe')
        subprocess.run([r'C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe','/nologo','/target:winexe','/out:'+str(fake),str(cs)],check=True)
        process=subprocess.Popen([str(fake)],creationflags=subprocess.CREATE_NO_WINDOW)
        try:
            time.sleep(.2)
            result=call('Physics',game,home,'-State','On',ok=False)
            assert 'Close '+game in result['error']
            for path,data in before.items():assert path.read_bytes()==data,path
        finally:process.terminate();process.wait()
        assert not list(home.rglob('*.tmp'))
        print(game,'PASS: full physics, fixed values, independent options, upgrade retention, restore, manual-change preservation, rollback, corrupt preset and running-game rejection',flush=True)
    print('Only fixture profiles used:',RUN)

if __name__=='__main__':main()
