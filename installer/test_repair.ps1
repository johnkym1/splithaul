$ErrorActionPreference='Stop'
$root=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$run=Join-Path $root ('research\component-repair-tests-'+[guid]::NewGuid().ToString('N'))
$payload=Join-Path $run 'payload'
New-Item -ItemType Directory -Path $payload -Force | Out-Null
Copy-Item -Path (Join-Path $PSScriptRoot 'build\payload\*') -Destination $payload -Recurse
$env:LOCALAPPDATA=Join-Path $run 'local'
Copy-Item -LiteralPath (Join-Path $root 'tools\ComponentRepair.ps1') -Destination $payload
$checks=0
function Check([bool]$value,[string]$message){if(!$value){throw $message};$script:checks++}
function Hash([string]$path){(Get-FileHash -LiteralPath $path).Hash}
function Repair([string]$game,[string]$kind,[string]$target,[bool]$success=$true){
    $log=Join-Path $run ($game+'-'+$kind+'-'+[guid]::NewGuid().ToString('N')+'.log')
    $p=Start-Process -FilePath "$env:SystemRoot\System32\WindowsPowerShell\v1.0\powershell.exe" -ArgumentList @('-NoProfile','-NonInteractive','-ExecutionPolicy','Bypass','-File',('"'+(Join-Path $payload 'ComponentRepair.ps1')+'"'),'-NonInteractive','-Game',$game,'-Kind',$kind,'-Target',('"'+$target+'"'),'-ResultPath',('"'+$log+'"')) -WindowStyle Hidden -Wait -PassThru
    Check (($p.ExitCode -eq 0) -eq $success) ('Unexpected repair exit '+$p.ExitCode+'; '+$log)
}
foreach($game in @('ATS','ETS2')){
    $exeName=if($game -eq 'ATS'){'amtrucks'}else{'eurotrucks2'}
    $folder=Join-Path $run $game
    New-Item -ItemType Directory -Path (Join-Path $folder 'mod'),(Join-Path $folder 'bin\win_x64\plugins') -Force | Out-Null
    Set-Content -LiteralPath (Join-Path $folder 'config.cfg') -Value 'fixture'
    if(Get-Process $exeName -ErrorAction SilentlyContinue){
        Repair $game 'mod' $folder $false
        Repair $game 'dll' $folder $false
        Check (@(Get-ChildItem (Join-Path $folder 'mod')).Count -eq 0) 'Running game guard wrote a mod'
        Write-Output ($game+': verified running-game guards; install checks deferred until closed.')
        continue
    }
    $pack=if($game -eq 'ATS'){'GT_ATS_Mods_Pack.scs'}else{'GT_ETS_Mods_Pack.scs'}
    $target=Join-Path $folder ('mod\'+$pack)
    $source=Join-Path $payload ('mods\'+$pack)
    $unrelated=Join-Path $folder 'mod\unrelated.scs'
    Set-Content $unrelated 'unrelated mod';$otherHash=Hash $unrelated
    Repair $game 'mod' $folder
    Check ((Hash $target) -eq (Hash $source)) 'First mod install differs'
    & powershell -NoProfile -NonInteractive -ExecutionPolicy Bypass -File (Join-Path $payload 'HeavyCargoTraffic.ps1') -Action Set -Game $game -GameHome $folder -State On | Out-Null
    if($LASTEXITCODE){throw 'Could not set fixture traffic option'}
    Repair $game 'mod' $folder
    $state=& powershell -NoProfile -NonInteractive -ExecutionPolicy Bypass -File (Join-Path $payload 'HeavyCargoTraffic.ps1') -Action Inspect -Game $game -GameHome $folder | ConvertFrom-Json
    Check ($state.enabled -eq $true) 'Reinstall lost the heavy traffic preference'
    Set-Content $target 'damaged mod';$damaged=Hash $target
    Repair $game 'mod' $folder
    Check ((Hash $target) -eq (Hash $source)) 'Damaged mod was not repaired'
    Check (@(Get-ChildItem (Join-Path $folder 'mod-backups\DispatchCompanion') -File | Where-Object {(Hash $_.FullName) -eq $damaged}).Count -gt 0) 'Damaged mod backup missing'
    Check ((Hash $unrelated) -eq $otherHash) 'Unrelated mod changed'
    $before=Hash $target
    $valid=[IO.File]::ReadAllBytes($source)
    try{Set-Content $source 'invalid source';Repair $game 'mod' $folder $false;Check ((Hash $target) -eq $before) 'Bad source modified installed mod'}finally{[IO.File]::WriteAllBytes($source,$valid)}
    Repair $game 'mod' (Join-Path $run 'missing-home') $false
    $appId=if($game -eq 'ATS'){'270880'}else{'227300'}
    $gameRoot=(Get-ItemProperty ('HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\Steam App '+$appId) -ErrorAction SilentlyContinue).InstallLocation
    if(!$gameRoot){$gameRoot=(Get-ItemProperty ('HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\Steam App '+$appId) -ErrorAction SilentlyContinue).InstallLocation}
    if(!$gameRoot){throw ('Cannot locate '+$game+' executable for the supported-build fixture')}
    Copy-Item -LiteralPath (Join-Path $gameRoot ('bin\win_x64\'+$exeName+'.exe')) -Destination (Join-Path $folder 'bin\win_x64')
    $dll=Join-Path $folder 'bin\win_x64\plugins\GT_Telemetry.dll'
    $otherDll=Join-Path $folder 'bin\win_x64\plugins\unrelated.dll'
    Set-Content $otherDll 'another plugin';$otherDllHash=Hash $otherDll
    Set-Content $dll 'original plugin before SplitHaul';$originalDllHash=Hash $dll
    Repair $game 'dll' $folder
    $dllSource=Join-Path $payload ('plugins\'+$game.ToLowerInvariant()+'\GT_Telemetry.dll')
    Check ((Hash $dll) -eq (Hash $dllSource)) 'DLL install differs'
    $originalBackup=Join-Path $payload ('plugin-backups\'+$game+'-original-'+$originalDllHash.ToLowerInvariant()+'.dll')
    Check ((Hash $originalBackup) -eq $originalDllHash) 'Original DLL backup missing'
    Set-Content $dll 'externally changed DLL';$changed=Hash $dll
    Repair $game 'dll' $folder
    Check ((Hash $dll) -eq (Hash $dllSource)) 'Changed DLL was not repaired'
    Check ((Hash (Join-Path $payload ('plugin-backups\'+$game+'-previous-'+$changed.ToLowerInvariant()+'.dll'))) -eq $changed) 'Changed DLL was not backed up'
    Remove-Item -LiteralPath $dll
    Repair $game 'dll' $folder
    Check ((Hash $dll) -eq (Hash $dllSource)) 'Missing DLL was not restored'
    Check ((Hash $otherDll) -eq $otherDllHash) 'Another plugin changed'
    Check ((Hash $originalBackup) -eq $originalDllHash) 'Repair lost original DLL restore backup'
    $stage=$dll+'.grumpyman-update.tmp'
    Set-Content $stage 'unfinished update'
    Repair $game 'dll' $folder $false
    Check ((Hash $dll) -eq (Hash $dllSource)) 'Staging conflict changed DLL'
    Remove-Item -LiteralPath $stage
    Set-Content (Join-Path $folder ('bin\win_x64\'+$exeName+'.exe')) 'unsupported game build'
    Repair $game 'dll' $folder $false
    Check ((Hash $dll) -eq (Hash $dllSource)) 'Unsupported game changed the DLL'
}
Write-Output ('PASS: '+$checks+' actual component installer checks. Fixtures: '+$run)
[ordered]@{checks=$checks;real_game_files_changed=$false;fixtures=$run} | ConvertTo-Json | Set-Content (Join-Path $run 'verification.json')
