"""Exercise actual preset changes, migrations and update retention in test homes."""
from pathlib import Path
import hashlib
import importlib.util
import json
import os
import re
import shutil
import subprocess
import uuid
import zipfile
from traffic_test_support import run_helper

ROOT=Path(__file__).resolve().parents[1]
RUN=ROOT/'research'/('daily-traffic-tests-'+uuid.uuid4().hex)
HELPER=ROOT/'tools/HeavyCargoTraffic.ps1'
SOURCE=ROOT/'trailer_mods/GT_Tanker_Combinations_ETS2.scs'
spec=importlib.util.spec_from_file_location('bundle',ROOT/'trailer_mods/bundle_daily_traffic.py')
bundle=importlib.util.module_from_spec(spec);spec.loader.exec_module(bundle)


def call(action,home,*args,ok=True):
    p=run_helper(RUN,HELPER,action,'ETS2',home,args)
    assert (p.returncode==0)==ok,p.stdout+p.stderr
    return json.loads(p.stdout)


def files(path):
    with zipfile.ZipFile(path) as z:
        assert z.testzip() is None
        return {n:z.read(n) for n in z.namelist()}


def hashfile(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()


def main():
    RUN.mkdir();home=RUN/'home';(home/'mod').mkdir(parents=True)
    config=home/'config.cfg';config.write_text('uset g_traffic "1"\n')
    save=home/'profiles/fixture/save/game.sii';save.parent.mkdir(parents=True);save.write_text('Do not touch')
    standalone=home/'mod/GT_Daily_Traffic_ETS2.scs'
    shutil.copy2(ROOT/'backups/traffic-accepted-0.1.1-test.scs',standalone)
    accepted_hash=hashfile(standalone)
    result=call('Install',home,'-Source',SOURCE)
    assert result['traffic_level']=='Heavy'
    assert not any(n.startswith(('def/','base/','dlc_')) for n in files(standalone))
    assert any(hashfile(p)==accepted_hash for p in (home/'mod-backups/DispatchCompanion').glob(standalone.name+'*.bak'))
    target=home/'mod'/SOURCE.name
    original=files(SOURCE)
    choices=bundle.presets()
    for level in ['Off','Light','Medium','Heavy']:
        previous=files(target)
        result=call('Traffic',home,'-Traffic',level)
        assert result['traffic_level']==level
        after=files(target)
        mutable=set()
        assert set(after)==set(original)
        for name in original:
            if name not in mutable: assert after[name]==previous[name],name
        for name,data in choices['Heavy'].items():assert after['base/'+name]==data
        assert result['traffic_live'] and (RUN/'local/MSDCLiveDispatchETS2/traffic_setting.json').exists()
        assert call('Inspect',home)['traffic_level']==level
        call('Set',home,'-State','On')
        assert call('Inspect',home)['traffic_level']==level
        call('Install',home,'-Source',SOURCE)
        state=call('Inspect',home)
        assert state['enabled'] and state['traffic_level']==level
        call('Set',home,'-State','Off')
        print(level,'PASS: saved live intensity, fixed Heavy baseline, heavy-cargo independence, upgrade retention',flush=True)
    # Off must stop every native road rule, not only the cars/trucks we tuned.
    heavy={m[1]:m[0] for m in bundle.daily.BLOCK.finditer(choices['Heavy'][bundle.daily.SPAWN].decode())}
    off={m[1]:m[0] for m in bundle.daily.BLOCK.finditer(choices['Off'][bundle.daily.SPAWN].decode())}
    for name,block in off.items():
        if name.startswith(('traffic_rule.s_train','traffic_rule.s_tram')) or not re.search(r'\brule:\s*"density"',block):
            assert block==heavy[name],name
        else:
            nums=[float(m[1].strip()) for m in bundle.daily.NUM.finditer(block)]
            assert all(n==0 for i,n in enumerate(nums) if i%3!=0),name
    for level in ['Light','Medium']:
        rules={m[1]:m[0] for m in bundle.daily.BLOCK.finditer(choices[level][bundle.daily.SPAWN].decode())}
        for short in bundle.daily.TUNING:
            name='traffic_rule.'+short
            lower=[float(m[1].strip()) for m in bundle.daily.NUM.finditer(rules[name])]
            upper=[float(m[1].strip()) for m in bundle.daily.NUM.finditer(heavy[name])]
            assert lower[::3]==upper[::3]
            assert all(0<a<b for a,b in zip(lower[1::3],upper[1::3]))
    # Damaged preset must fail before writes, and the standalone must remain retired.
    before=hashfile(target)
    broken=RUN/'broken.scs';shutil.copy2(SOURCE,broken)
    contents=files(broken);contents['splithaul_traffic/presets/light/def/traffic_data.sii']=b'corrupt'
    with zipfile.ZipFile(broken,'w',zipfile.ZIP_DEFLATED) as z:
        for n,data in contents.items():z.writestr(n,data)
    call('Install',home,'-Source',broken,ok=False)
    assert hashfile(target)==before
    # Guard must apply to density as well as the existing heavy-cargo controls.
    cs=RUN/'sleeper.cs';cs.write_text('class Sleeper { static void Main() { System.Threading.Thread.Sleep(60000); } }')
    exe=RUN/'eurotrucks2.exe'
    subprocess.run([r'C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe','/nologo','/target:winexe','/out:'+str(exe),str(cs)],check=True)
    process=subprocess.Popen([str(exe)],creationflags=subprocess.CREATE_NO_WINDOW)
    try:
        failure=call('Traffic',home,'-Traffic','Off',ok=False)
        assert not failure['ok']
        assert hashfile(target)==before
        # A fresh plugin heartbeat permits preference updates while the SCS stays byte-identical.
        import time
        status=RUN/'local/MSDCLiveDispatchETS2/traffic_status.json'
        status.write_text(json.dumps(dict(schema=1,game='ets2',pid=process.pid,available=True,updated_utc_ms=int(time.time()*1000))))
        result=call('Traffic',home,'-Traffic','Off')
        assert result['pending'] and result['traffic_level']=='Off' and hashfile(target)==before
        status.write_text(json.dumps(dict(schema=1,game='ets2',pid=process.pid,available=True,updated_utc_ms=1)))
        assert not call('Traffic',home,'-Traffic','Heavy',ok=False)['ok']
        assert call('Inspect',home)['traffic_level']=='Off'
    finally:process.terminate();process.wait()
    assert config.read_text()=='uset g_traffic "1"\n' and save.read_text()=='Do not touch'
    assert not list((home/'mod').glob('*.tmp'))
    # Upgrade a 0.3.20 Medium package: retain its choice, restore full Heavy definitions.
    oldhome=RUN/'old';(oldhome/'mod').mkdir(parents=True);(oldhome/'config.cfg').write_text('fixture')
    old=files(ROOT/'research/live-traffic-20261202/before/trailer_mods/GT_Tanker_Combinations_ETS2.scs')
    meta=json.loads(old['splithaul_traffic.json']);meta['level']='Medium';old['splithaul_traffic.json']=json.dumps(meta).encode()
    for name,data in choices['Medium'].items():old['base/'+name]=data
    with zipfile.ZipFile(oldhome/'mod'/SOURCE.name,'w',zipfile.ZIP_DEFLATED) as z:
        for name,data in old.items():z.writestr(name,data)
    assert call('Install',oldhome,'-Source',SOURCE)['traffic_level']=='Medium'
    new=files(oldhome/'mod'/SOURCE.name)
    for name,data in choices['Heavy'].items():assert new['base/'+name]==data
    print('PASS: migration preserves choice, fixed baseline, corrupted preset rejection, live heartbeat/PID/staleness guards, no loaded SCS writes, config/save preservation. Evidence:',RUN)


if __name__=='__main__':main()
