param(
    [Parameter(Mandatory=$true)][ValidateSet('ATS','ETS2')][string]$Game,
    [Parameter(Mandatory=$true)][ValidateSet('mod','dll')][string]$Kind,
    [string]$Target='',
    [string]$ResultPath='',
    [switch]$NonInteractive
)
$ErrorActionPreference='Stop'
$appFolder=$PSScriptRoot
$gameId=$Game.ToLowerInvariant()
$processName=if($Game -eq 'ATS'){'amtrucks'}else{'eurotrucks2'}
$folderName=if($Game -eq 'ATS'){'American Truck Simulator'}else{'Euro Truck Simulator 2'}
$stateFile=Join-Path $appFolder 'plugin-install-state.ini'
$utf8=New-Object Text.UTF8Encoding($false)
Add-Type @'
using System;
using System.Text;
using System.Runtime.InteropServices;
public static class SplitHaulRepairIni {
 [DllImport("kernel32.dll", CharSet=CharSet.Unicode)] public static extern uint GetPrivateProfileString(string section,string key,string fallback,StringBuilder value,uint size,string path);
 [DllImport("kernel32.dll", CharSet=CharSet.Unicode)] public static extern bool WritePrivateProfileString(string section,string key,string value,string path);
}
'@
function ReadIni([string]$file,[string]$section,[string]$key,[string]$fallback=''){
    $value=New-Object Text.StringBuilder 32768
    $null=[SplitHaulRepairIni]::GetPrivateProfileString($section,$key,$fallback,$value,32768,$file)
    $value.ToString()
}
function WriteIni([string]$file,[string]$section,[string]$key,[string]$value){
    if(![SplitHaulRepairIni]::WritePrivateProfileString($section,$key,$value,$file)){throw 'Could not save installation information.'}
}
function Hash([string]$path){(Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant()}
function Closed {
    if(@(Get-Process -ErrorAction Stop | Where-Object {$_.ProcessName -ieq $processName}).Count){throw ('Close '+$Game+' normally before installing its components.')}
}
function VerifiedSource([string]$relative){
    $entries=@($manifest.files | Where-Object {$_.path -ceq $relative})
    $path=Join-Path $appFolder $relative
    if($entries.Count -ne 1 -or ![IO.File]::Exists($path) -or (Hash $path) -cne $entries[0].sha256){throw ('Bundled file is missing or damaged: '+$relative+'. Reinstall the current SplitHaul application.')}
    return $path
}
function Backup([string]$path,[string]$label){
    $hash=Hash $path
    $directory=Join-Path $appFolder 'plugin-backups'
    [IO.Directory]::CreateDirectory($directory) | Out-Null
    $backup=Join-Path $directory ($Game+'-'+$label+'-'+$hash+'.dll')
    if(![IO.File]::Exists($backup)){[IO.File]::Copy($path,$backup,$false)}
    if((Hash $backup) -cne $hash){throw 'DLL backup verification failed. Existing plugin was preserved.'}
    return $backup
}
function Reply([bool]$ok,[string]$message){
    if($ResultPath){[IO.File]::WriteAllText($ResultPath,(@{ok=$ok;message=$message;game=$Game;kind=$Kind;target=$Target}|ConvertTo-Json),$utf8)}
    if(!$NonInteractive){
        $icon=if($ok){[Windows.Forms.MessageBoxIcon]::Information}else{[Windows.Forms.MessageBoxIcon]::Error}
        [Windows.Forms.MessageBox]::Show($message,'SplitHaul component installer',[Windows.Forms.MessageBoxButtons]::OK,$icon) | Out-Null
    }
}
try {
    if(!$NonInteractive){Add-Type -AssemblyName System.Windows.Forms}
    Closed
    $manifest=Get-Content -LiteralPath (Join-Path $appFolder 'package-manifest.json') -Raw | ConvertFrom-Json
    if($manifest.product -cne 'SplitHaul by grumpyman'){throw 'The SplitHaul package manifest is invalid.'}
    if($Kind -eq 'mod'){
        $pack=if($Game -eq 'ATS'){'GT_ATS_Mods_Pack.scs'}else{'GT_ETS_Mods_Pack.scs'}
        $source=VerifiedSource ('mods/'+$pack)
        $helper=VerifiedSource 'HeavyCargoTraffic.ps1'
        $null=VerifiedSource 'MapCatalogBuilder.exe'
        $suggested=ReadIni (Join-Path $appFolder 'game-homes.ini') 'Games' $Game (Join-Path ([Environment]::GetFolderPath('MyDocuments')) $folderName)
        $description=$Game+': choose the data folder containing config.cfg (usually Documents). Existing mod files will be backed up; readable traffic and physics choices will be preserved.'
    }else{
        $source=VerifiedSource ('plugins/'+$gameId+'/GT_Telemetry.dll')
        $oldTarget=ReadIni $stateFile $Game 'Target'
        $suggested=''
        if($oldTarget){$suggested=$oldTarget;1..4 | ForEach-Object {$suggested=Split-Path $suggested}}
        $appId=if($Game -eq 'ATS'){'270880'}else{'227300'}
        if(!$suggested){foreach($base in @('HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\','HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\')){
            $item=Get-ItemProperty ($base+'Steam App '+$appId) -ErrorAction SilentlyContinue
            if($item.InstallLocation){$suggested=$item.InstallLocation;break}
        }}
        if(!$suggested){$steam=(Get-ItemProperty 'HKCU:\Software\Valve\Steam' -ErrorAction SilentlyContinue).SteamPath;if($steam){$suggested=Join-Path $steam ('steamapps\common\'+$folderName)}}
        $description=$Game+': choose the main game folder containing bin\win_x64. GT_Telemetry.dll will be installed; any changed copy will be backed up. Other plugins are preserved.'
    }
    if(!$Target){
        if($NonInteractive){throw 'A destination folder is required.'}
        $dialog=New-Object Windows.Forms.FolderBrowserDialog
        try{
            $dialog.Description=$description;$dialog.ShowNewFolderButton=$false
            if($suggested -and [IO.Directory]::Exists($suggested)){$dialog.SelectedPath=$suggested}
            if($dialog.ShowDialog() -ne [Windows.Forms.DialogResult]::OK){exit 2}
            $Target=$dialog.SelectedPath
        }finally{$dialog.Dispose()}
    }
    $Target=[IO.Path]::GetFullPath($Target).TrimEnd('\')
    Closed
    if($Kind -eq 'mod'){
        if(![IO.File]::Exists((Join-Path $Target 'config.cfg'))){throw 'Choose the game data folder containing config.cfg, not the Steam game folder or its mod subfolder.'}
        $result=Join-Path ([IO.Path]::GetTempPath()) ('splithaul-mod-'+[guid]::NewGuid().ToString('N')+'.json')
        try{
            & "$env:SystemRoot\System32\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -NonInteractive -ExecutionPolicy Bypass -File $helper -Action Install -Game $Game -GameHome $Target -Source $source -ResultPath $result | Out-Null
            $exitCode=$LASTEXITCODE
            $data=Get-Content -LiteralPath $result -Raw | ConvertFrom-Json
            if($exitCode -ne 0 -or !$data.ok){throw $data.error}
        }finally{if([IO.File]::Exists($result)){[IO.File]::Delete($result)}}
        WriteIni (Join-Path $appFolder 'game-homes.ini') 'Games' $Game $Target
        Reply $true ($Game+' mod pack installed and verified. Enable it in the game Mod Manager if this is a first install. If a damaged package had unreadable options, check traffic and physics in SplitHaul Options before driving.')
    }else{
        $exe=Join-Path $Target ('bin\win_x64\'+$processName+'.exe')
        if(![IO.File]::Exists($exe)){throw ('Choose the game installation folder. Missing: '+$exe)}
        if((Hash $exe) -cnotin @($manifest.supported_game_sha256.$gameId)){throw 'This game build is not supported by the bundled DLL. Update SplitHaul before reinstalling the plugin.'}
        $dll=Join-Path $Target 'bin\win_x64\plugins\GT_Telemetry.dll'
        if($oldTarget -and ![string]::Equals([IO.Path]::GetFullPath($oldTarget),$dll,[StringComparison]::OrdinalIgnoreCase)){throw 'This plugin was previously installed in a different game folder. Restore that installation before changing its location.'}
        [IO.Directory]::CreateDirectory((Split-Path $dll)) | Out-Null
        $original=if([IO.File]::Exists($dll)){Hash $dll}else{''}
        $newHash=Hash $source
        if(!$oldTarget){
            $backup=if($original){Backup $dll 'original'}else{''}
            WriteIni $stateFile $Game 'OriginalBackup' $backup
            WriteIni $stateFile $Game 'OriginalHash' $original
        }
        if($original -and $original -cne $newHash){$null=Backup $dll 'previous'}
        $stage=$dll+'.grumpyman-update.tmp'
        if([IO.File]::Exists($stage)){throw 'An unfinished DLL update exists. The existing plugin was preserved.'}
        try{
            [IO.File]::Copy($source,$stage,$false)
            if((Hash $stage) -cne $newHash){throw 'Staged DLL verification failed.'}
            Closed
            $current=if([IO.File]::Exists($dll)){Hash $dll}else{''}
            if($current -cne $original){throw 'The plugin changed during repair. Retry after the other update finishes.'}
            if($current){[IO.File]::Replace($stage,$dll,[NullString]::Value)}else{[IO.File]::Move($stage,$dll)}
            if((Hash $dll) -cne $newHash){throw 'Installed DLL verification failed.'}
            WriteIni $stateFile $Game 'Target' $dll
            WriteIni $stateFile $Game 'InstalledHash' $newHash
        }finally{if([IO.File]::Exists($stage)){[IO.File]::Delete($stage)}}
        Reply $true ($Game+' DLL set installed and verified. Start the game normally to load it.')
    }
    exit 0
}catch{
    Reply $false $_.Exception.Message
    exit 1
}
