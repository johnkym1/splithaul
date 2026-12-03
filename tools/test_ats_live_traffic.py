"""Real helper tests on isolated ATS/ETS2 homes; no user game files touched."""
from pathlib import Path
import hashlib,json,shutil,subprocess,time,uuid,zipfile
from traffic_test_support import run_helper
ROOT=Path(__file__).resolve().parents[1]
RUN=ROOT/'research'/('ats-live-tests-'+uuid.uuid4().hex)
HELPER=ROOT/'tools/HeavyCargoTraffic.ps1'
def call(action,game,*args,ok=True):
    p=run_helper(RUN,HELPER,action,game,RUN/game,args)
    assert (p.returncode==0)==ok,p.stdout+p.stderr
    return json.loads(p.stdout)
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def main():
    RUN.mkdir()
    for game in ['ATS','ETS2']:
        home=RUN/game;(home/'mod').mkdir(parents=True);(home/'config.cfg').write_text('Do not change')
        source=ROOT/f'trailer_mods/GT_{"ETS" if game == "ETS2" else "ATS"}_Mods_Pack.scs'
        call('Install',game,'-Source',source)
    call('Traffic','ETS2','-Traffic','Medium')
    ets_pref=RUN/'local/MSDCLiveDispatchETS2/traffic_setting.json';ets_before=sha(ets_pref)
    target=RUN/'ATS/mod/GT_ATS_Mods_Pack.scs';before=sha(target)
    for level in ['Off','Light','Medium','Heavy']:
        result=call('Traffic','ATS','-Traffic',level)
        assert result['traffic_live'] and result['traffic_level']==level
        assert sha(target)==before and sha(ets_pref)==ets_before
        assert call('Inspect','ATS')['traffic_level']==level
        call('Set','ATS','-State','On');call('Install','ATS','-Source',ROOT/'trailer_mods/GT_ATS_Mods_Pack.scs')
        assert call('Inspect','ATS')['traffic_level']==level
        call('Set','ATS','-State','Off');before=sha(target)
    # Real named sleeper exercises the guard without involving a real game.
    cs=RUN/'sleeper.cs';cs.write_text('class Sleeper {static void Main(){System.Threading.Thread.Sleep(60000);}}')
    exe=RUN/'amtrucks.exe'
    subprocess.run([r'C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe','/nologo','/target:winexe','/out:'+str(exe),str(cs)],check=True)
    process=subprocess.Popen([str(exe)],creationflags=subprocess.CREATE_NO_WINDOW)
    try:
        assert not call('Traffic','ATS','-Traffic','Off',ok=False)['ok']
        status=RUN/'local/MSDCLiveDispatch/traffic_status.json'
        def heartbeat(game='ats',pid=None,available=True,stamp=None):
            status.write_text(json.dumps(dict(schema=1,game=game,pid=process.pid if pid is None else pid,available=available,updated_utc_ms=int(time.time()*1000) if stamp is None else stamp)))
        heartbeat(game='ets2');assert not call('Traffic','ATS','-Traffic','Off',ok=False)['ok']
        heartbeat(pid=1);assert not call('Traffic','ATS','-Traffic','Off',ok=False)['ok']
        heartbeat(stamp=1);assert not call('Traffic','ATS','-Traffic','Off',ok=False)['ok']
        heartbeat(available=False);assert not call('Traffic','ATS','-Traffic','Off',ok=False)['ok']
        heartbeat();assert call('Traffic','ATS','-Traffic','Off')['pending']
        assert sha(target)==before and sha(ets_pref)==ets_before
        assert not call('Set','ATS','-State','On',ok=False)['ok']
    finally:process.terminate();process.wait()
    for game in ['ATS','ETS2']:assert (RUN/game/'config.cfg').read_text()=='Do not change'
    print('PASS: all ATS levels, per-game persistence/isolation, upgrade retention, heavy-cargo independence, live heartbeat/game/PID/expiry guards, no SCS/config writes. Evidence:',RUN)
if __name__=='__main__':main()
