"""Isolate helper fixtures from real games and the user's saved preferences.

Only process enumeration is scoped to this test run; production helper code is
executed unchanged. The tests launch real sleeper processes inside that scope
to exercise the running-game guard and live heartbeat checks.
"""
import json
import os
from pathlib import Path
import subprocess
import uuid


def run_helper(run, helper, action, game, home, args):
    run=Path(run).resolve();home=Path(home).resolve()
    assert home.is_relative_to(run)
    wrapper=run/'invoke-helper.ps1'
    if not wrapper.exists():
        wrapper.write_text(r'''param([string]$InputFile)
$ErrorActionPreference='Stop'
$inputData=Get-Content -LiteralPath $InputFile -Raw | ConvertFrom-Json
$script:fixtureRoot=[IO.Path]::GetFullPath($PSScriptRoot).TrimEnd('\')+'\'
$env:SPLITHAUL_TRAFFIC_FIXTURE_ROOT=$script:fixtureRoot
if(!([IO.Path]::GetFullPath($inputData.GameHome)).StartsWith($script:fixtureRoot,[StringComparison]::OrdinalIgnoreCase)){throw 'Not a test home'}
function Get-Process {
    [CmdletBinding()]param()
    Microsoft.PowerShell.Management\Get-Process | Where-Object {$_.Path -and $_.Path.StartsWith($env:SPLITHAUL_TRAFFIC_FIXTURE_ROOT,[StringComparison]::OrdinalIgnoreCase)}
}
$params=@{}
foreach($property in $inputData.PSObject.Properties){if($property.Name -ne 'Helper'){$params[$property.Name]=$property.Value}}
& $inputData.Helper @params
exit $LASTEXITCODE
''')
    values=dict(Helper=str(helper),Action=action,Game=game,GameHome=str(home))
    assert len(args)%2==0
    values.update({str(args[i]).removeprefix('-'):str(args[i+1]) for i in range(0,len(args),2)})
    path=run/(uuid.uuid4().hex+'.json');path.write_text(json.dumps(values))
    return subprocess.run(['powershell','-NoProfile','-NonInteractive','-ExecutionPolicy','Bypass','-File',str(wrapper),'-InputFile',str(path)],
        capture_output=True,text=True,env={**os.environ,'LOCALAPPDATA':str(run/'local')})
