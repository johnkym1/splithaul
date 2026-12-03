param(
    [Parameter(Mandatory=$true)][ValidateSet('Inspect','Set','Install','Traffic','Physics')][string]$Action,
    [Parameter(Mandatory=$true)][ValidateSet('ATS','ETS2')][string]$Game,
    [Parameter(Mandatory=$true)][string]$GameHome,
    [ValidateSet('On','Off')][string]$State='Off',
    [ValidateSet('Off','Light','Medium','Heavy')][string]$Traffic='Heavy',
    [string]$Source='',
    [string]$ResultPath=''
)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
$filename=if($Game -eq 'ETS2'){'GT_ETS_Mods_Pack.scs'}else{'GT_ATS_Mods_Pack.scs'}
$homePath=[IO.Path]::GetFullPath($GameHome)
$target=Join-Path $homePath ('mod\'+$filename)
$previousPack=Join-Path $homePath ('mod\GT_Tanker_Combinations_'+$Game+'.scs')
$previousPresent=Test-Path -LiteralPath $previousPack
$installed=if(Test-Path -LiteralPath $target){$target}elseif($previousPresent){$previousPack}else{$target}
# Existing installations remain controllable until their installer upgrade.
if($Action -ne 'Install'){$target=$installed}
$legacy=Join-Path $homePath ('mod\GT_Heavy_Cargo_Traffic_'+$Game+'.scs')
$dailyLegacy=Join-Path $homePath 'mod\GT_Daily_Traffic_ETS2.scs'
$gate='dlc_heavy_cargo/def/vehicle/traffic_storage_trailer_semi.gt_hc_'+$Game.ToLowerInvariant()+'.sii'
$gameId=$Game.ToLowerInvariant()
$processName=if($Game -eq 'ATS'){'amtrucks'}else{'eurotrucks2'}
$utf8=New-Object Text.UTF8Encoding($false)
function Closed {
    # A failed process enumeration is an error, never permission to write.
    $running=@(Get-Process -ErrorAction Stop | Where-Object {$_.ProcessName -ieq $processName})
    if($running.Count){throw ('Close '+$Game+' before changing next-launch mod settings.')}
}
function Hash([string]$path){
    $stream=[IO.File]::OpenRead($path);$algorithm=[Security.Cryptography.SHA256]::Create()
    try{return ([BitConverter]::ToString($algorithm.ComputeHash($stream))).Replace('-','').ToLowerInvariant()}
    finally{$stream.Dispose();$algorithm.Dispose()}
}
function TextEntry($zip,[string]$name){
    $entry=$zip.GetEntry($name);if(!$entry){throw ('Missing mod entry: '+$name)}
    $reader=New-Object IO.StreamReader($entry.Open(),[Text.Encoding]::UTF8)
    try{return $reader.ReadToEnd()}finally{$reader.Dispose()}
}
function Metadata([string]$path){
    $zip=[IO.Compression.ZipFile]::OpenRead($path)
    try{
        if(!$zip.GetEntry('splithaul_heavy_cargo.json')){return $null}
        $meta=(TextEntry $zip 'splithaul_heavy_cargo.json') | ConvertFrom-Json
        if($meta.schema -ne 1 -or $meta.game -cne $Game -or $meta.enabled -isnot [bool]){throw 'Unsupported heavy-cargo package metadata.'}
        $storage=TextEntry $zip $gate
        $includes=@([regex]::Matches($storage,'@include\s+"([^"]+)"'))
        if($meta.enabled -and $includes.Count -ne $meta.loads){throw 'Heavy-cargo setting does not match its traffic entries.'}
        if(!$meta.enabled -and $includes.Count){throw 'Disabled heavy-cargo setting still registers traffic.'}
        return $meta
    }finally{$zip.Dispose()}
}
function Put($zip,[string]$name,[string]$text){
    if($zip.Mode -ne [IO.Compression.ZipArchiveMode]::Create){$old=$zip.GetEntry($name);if($old){$old.Delete()}}
    $entry=$zip.CreateEntry($name,[IO.Compression.CompressionLevel]::Optimal)
    $writer=New-Object IO.StreamWriter($entry.Open(),$utf8)
    try{$writer.Write($text)}finally{$writer.Dispose()}
}
function EntryHash($zip,[string]$name){
    $entry=$zip.GetEntry($name);if(!$entry){throw ('Missing traffic entry: '+$name)}
    $stream=$entry.Open();$algorithm=[Security.Cryptography.SHA256]::Create()
    try{return ([BitConverter]::ToString($algorithm.ComputeHash($stream))).Replace('-','').ToLowerInvariant()}
    finally{$stream.Dispose();$algorithm.Dispose()}
}
function DailyMetadata([string]$path){
    $zip=[IO.Compression.ZipFile]::OpenRead($path)
    try{
        if(!$zip.GetEntry('splithaul_traffic.json')){return $null}
        $meta=(TextEntry $zip 'splithaul_traffic.json') | ConvertFrom-Json
        if($meta.schema -notin @(1,2) -or $meta.game -cne $Game -or $meta.level -cnotin @('Off','Light','Medium','Heavy')){throw 'Invalid daily traffic metadata.'}
        if($meta.schema -eq 2 -and ($meta.level -cne 'Heavy' -or $meta.runtime -cne 'g_traffic')){throw 'Invalid live traffic baseline.'}
        foreach($level in @('Off','Light','Medium','Heavy')){
            foreach($name in @('def/world/traffic_rules_spawn.sui','def/traffic_data.sii')){
                $item=$meta.presets.$level.$name
                $expected='splithaul_traffic/presets/'+$level.ToLowerInvariant()+'/'+$name
                if($item.path -cne $expected -or $item.sha256 -cnotmatch '^[0-9a-f]{64}$' -or (EntryHash $zip $expected) -cne $item.sha256){throw ('Invalid traffic preset: '+$level)}
                if($level -ceq $meta.level -and (EntryHash $zip ('base/'+$name)) -cne $item.sha256){throw 'Active traffic files do not match the selected preset.'}
            }
        }
        return $meta
    }finally{$zip.Dispose()}
}
function ConfigureDaily([string]$path,[string]$level){
    $meta=DailyMetadata $path
    if(!$meta){throw 'Install the updated GT mod to change traffic.'}
    if($meta.schema -eq 2){return} # Fixed Heavy definitions; intensity is a live preference.
    if($meta.level -ceq $level){return}
    $zip=[IO.Compression.ZipFile]::Open($path,[IO.Compression.ZipArchiveMode]::Update)
    try{
        foreach($name in @('def/world/traffic_rules_spawn.sui','def/traffic_data.sii')){Put $zip ('base/'+$name) (TextEntry $zip $meta.presets.$level.$name.path)}
        $meta.level=$level
        Put $zip 'splithaul_traffic.json' (($meta | ConvertTo-Json -Depth 8)+"`n")
    }finally{$zip.Dispose()}
    if((DailyMetadata $path).level -cne $level){throw 'Traffic setting verification failed.'}
}
function DailyLegacyActive {
    if($Game -ne 'ETS2' -or !(Test-Path -LiteralPath $dailyLegacy)){return $false}
    $zip=[IO.Compression.ZipFile]::OpenRead($dailyLegacy)
    try{
        if(!$zip.GetEntry('def/world/traffic_rules_spawn.sui')){return $false}
        if(!$zip.GetEntry('gt_daily_traffic.json')){throw 'Unrecognized standalone daily traffic mod; preserve it and resolve the conflict manually.'}
        $meta=(TextEntry $zip 'gt_daily_traffic.json') | ConvertFrom-Json
        if($meta.game -cne 'ETS2'){throw 'Unrecognized daily traffic metadata.'}
        return $true
    }finally{$zip.Dispose()}
}
function Configure([string]$path,[bool]$enabled){
    $meta=Metadata $path;if(!$meta){throw 'Install the current GT mod before changing heavy-cargo traffic.'}
    if($meta.enabled -eq $enabled){return}
    $zip=[IO.Compression.ZipFile]::Open($path,[IO.Compression.ZipArchiveMode]::Update)
    try{
        $prefix='dlc_heavy_cargo/def/vehicle/trailer/gt_hc_'+$Game.ToLowerInvariant()+'_'
        $entries=@($zip.Entries | Where-Object {$_.FullName.StartsWith($prefix) -and $_.FullName.EndsWith('.sui')} | Sort-Object FullName)
        if($entries.Count -ne $meta.loads){throw 'Incomplete heavy-cargo definitions.'}
        $storage="SiiNunit`n{`n"
        if($enabled){foreach($entry in $entries){$storage+='@include "trailer/'+$entry.Name+'"'+"`n"}}
        $storage+="}`n"
        Put $zip $gate $storage
        $meta.enabled=$enabled
        Put $zip 'splithaul_heavy_cargo.json' (($meta | ConvertTo-Json)+"`n")
    }finally{$zip.Dispose()}
    if((Metadata $path).enabled -ne $enabled){throw 'Could not verify the requested heavy-cargo setting.'}
}
function LegacyActive {
    if(!(Test-Path -LiteralPath $legacy)){return $false}
    $zip=[IO.Compression.ZipFile]::OpenRead($legacy)
    try{
        return @($zip.Entries | Where-Object {$_.FullName.StartsWith('def/vehicle/traffic_storage_trailer_semi.gt_hc_')}).Count -gt 0
    }finally{$zip.Dispose()}
}
function Backup([string]$path){
    if(!(Test-Path -LiteralPath $path)){return ''}
    $hash=Hash $path
    $folder=Join-Path $homePath 'mod-backups\DispatchCompanion'
    [IO.Directory]::CreateDirectory($folder) | Out-Null
    $copy=Join-Path $folder ([IO.Path]::GetFileName($path)+'.'+$hash+'.bak')
    if(!(Test-Path -LiteralPath $copy)){[IO.File]::Copy($path,$copy,$false)}
    if((Hash $copy) -ne $hash){throw 'Backup verification failed; no mod was changed.'}
    return $copy
}
function Replace([string]$stage,[string]$path){
    if([IO.File]::Exists($path)){[IO.File]::Replace($stage,$path,[NullString]::Value)}else{[IO.File]::Move($stage,$path)}
}
function Reply($value){
    $text=$value | ConvertTo-Json -Depth 5
    if($ResultPath){[IO.File]::WriteAllText([IO.Path]::GetFullPath($ResultPath),$text,$utf8)}
    $text
}
function TrafficFolder {return Join-Path $env:LOCALAPPDATA $(if($Game -eq 'ETS2'){'MSDCLiveDispatchETS2'}else{'MSDCLiveDispatch'})}
function TrafficPreference {
    $path=Join-Path (TrafficFolder) 'traffic_setting.json'
    if(!(Test-Path -LiteralPath $path)){return $null}
    $pref=Get-Content -LiteralPath $path -Raw | ConvertFrom-Json
    if($pref.schema -ne 1 -or $pref.game -cne $gameId -or $pref.level -cnotin @('Off','Light','Medium','Heavy') -or $pref.revision -cnotmatch '^[a-f0-9]{32}$'){throw 'Invalid saved traffic setting.'}
    return $pref
}
function SaveTrafficPreference([string]$level){
    $folder=TrafficFolder
    [IO.Directory]::CreateDirectory($folder) | Out-Null
    $path=Join-Path $folder 'traffic_setting.json'
    $stage=$path+'.'+[guid]::NewGuid().ToString('N')+'.tmp'
    $value=@{schema=1;game=$gameId;level=$level;revision=[guid]::NewGuid().ToString('N')}
    try{[IO.File]::WriteAllText($stage,($value | ConvertTo-Json),$utf8);Replace $stage $path}
    finally{if([IO.File]::Exists($stage)){[IO.File]::Delete($stage)}}
    return TrafficPreference
}
function DailyLevel($daily){
    if(!$daily){return ''}
    if($daily.schema -eq 2){$pref=TrafficPreference;if($pref){return $pref.level}}
    return $daily.level
}
function PhysicsMetadata([string]$path){
    $zip=[IO.Compression.ZipFile]::OpenRead($path)
    try{
        if(!$zip.GetEntry('splithaul_physics.json')){return $null}
        foreach($name in @('splithaul_physics.json','splithaul_physics/elisium/physics.sii')){
            if(@($zip.Entries | Where-Object {$_.FullName -ceq $name}).Count -ne 1){throw 'Ambiguous physics archive entries.'}
        }
        if(@($zip.Entries | Where-Object {$_.FullName -ceq 'base/def/vehicle/physics.sii'}).Count -gt 1){throw 'Duplicate active physics definition.'}
        $meta=(TextEntry $zip 'splithaul_physics.json') | ConvertFrom-Json
        if($meta.schema -ne 1 -or $meta.game -cne $Game -or $meta.enabled -isnot [bool] -or $meta.preset -cne 'splithaul_physics/elisium/physics.sii' -or $meta.sha256 -cnotmatch '^[a-f0-9]{64}$'){throw 'Invalid physics preset metadata.'}
        if((EntryHash $zip $meta.preset) -cne $meta.sha256){throw 'Physics preset checksum failed.'}
        $expected=@{'config.cfg'=@('g_truck_stability','g_suspension_stiffness','g_cabin_suspension_stiffness');'config_local.cfg'=@('g_brake_intensity')}
        if(@($meta.settings.PSObject.Properties).Count -ne 2){throw 'Invalid physics settings.'}
        foreach($file in $expected.Keys){
            $settings=$meta.settings.$file
            if(@($settings.PSObject.Properties).Count -ne $expected[$file].Count){throw 'Incomplete physics settings.'}
            foreach($key in $expected[$file]){
                $value=[string]$settings.$key
                if($value -cnotmatch '^[0-9]+(\.[0-9]+)?$' -or [double]::Parse($value,[Globalization.CultureInfo]::InvariantCulture) -gt 3){throw 'Invalid physics setting value.'}
            }
        }
        $active=$zip.GetEntry('base/def/vehicle/physics.sii')
        if($meta.enabled){if(!$active -or (EntryHash $zip $active.FullName) -cne $meta.sha256){throw 'Active physics does not match the selected preset.'}}
        elseif($active){throw 'Disabled physics still has an active definition.'}
        return $meta
    }finally{$zip.Dispose()}
}
function ConfigurePhysics([string]$path,[bool]$on){
    $meta=PhysicsMetadata $path
    if(!$meta){throw 'Install the updated GT mod to use Elisium physics.'}
    if($meta.enabled -eq $on){return}
    $zip=[IO.Compression.ZipFile]::Open($path,[IO.Compression.ZipArchiveMode]::Update)
    try{
        $name='base/def/vehicle/physics.sii'
        $old=$zip.GetEntry($name);if($old){$old.Delete()}
        if($on){
            $inputStream=$zip.GetEntry($meta.preset).Open()
            $outputStream=$zip.CreateEntry($name,[IO.Compression.CompressionLevel]::Optimal).Open()
            try{$inputStream.CopyTo($outputStream)}finally{$inputStream.Dispose();$outputStream.Dispose()}
        }
        $meta.enabled=$on
        Put $zip 'splithaul_physics.json' (($meta | ConvertTo-Json -Depth 8)+"`n")
    }finally{$zip.Dispose()}
    if((PhysicsMetadata $path).enabled -ne $on){throw 'Physics package verification failed.'}
}
function PhysicsConfigPath([string]$relative){
    if($relative -cnotmatch '^(profiles|steam_profiles)/[a-fA-F0-9]+/config(_local)?\.cfg$'){throw 'Invalid physics profile path.'}
    $path=Join-Path $homePath $relative
    foreach($part in @((Split-Path (Split-Path $path)),(Split-Path $path),$path)){
        if((Test-Path -LiteralPath $part) -and ((Get-Item -LiteralPath $part).Attributes -band [IO.FileAttributes]::ReparsePoint)){throw 'Physics settings cannot follow a profile link.'}
    }
    return $path
}
function ConfigValue([string]$text,[string]$key){
    $matches=[regex]::Matches($text,'(?m)^uset '+[regex]::Escape($key)+' "([^"\r\n]*)"\r?$')
    if($matches.Count -gt 1){throw ('Duplicate profile setting: '+$key)}
    if($matches.Count){return $matches[0].Groups[1].Value}
    return $null
}
function SetConfigValue([string]$text,[string]$key,$value){
    $pattern='(?m)^uset '+[regex]::Escape($key)+' "[^"\r\n]*"\r?\n?'
    $replacement=if($null -eq $value){''}else{'uset '+$key+' "'+$value+'"'+$(if($text.Contains("`r`n")){"`r`n"}else{"`n"})}
    if([regex]::IsMatch($text,$pattern)){return [regex]::Replace($text,$pattern,[Text.RegularExpressions.MatchEvaluator]{param($m) $replacement})}
    if(!$replacement){return $text}
    if($text -and !$text.EndsWith("`n")){$text+="`n"}
    return $text+$replacement
}
function StagePhysicsFile([string]$path,[string]$text){
    $exists=[IO.File]::Exists($path)
    $hash=if($exists){Hash $path}else{''}
    [IO.Directory]::CreateDirectory((Split-Path $path)) | Out-Null
    $stage=$path+'.'+[guid]::NewGuid().ToString('N')+'.tmp'
    [IO.File]::WriteAllText($stage,$text,$utf8)
    return [pscustomobject]@{path=$path;stage=$stage;original=$hash;expected=(Hash $stage);backup='';changed=$false}
}
function PreparePackMigration($changes){
    $reader=Join-Path $PSScriptRoot 'MapCatalogBuilder.exe'
    if(!(Test-Path -LiteralPath $reader)){$reader=Join-Path $PSScriptRoot 'catalog-build\MapCatalogBuilder.exe'}
    if(!(Test-Path -LiteralPath $reader)){throw 'The profile migration helper is missing. Reinstall SplitHaul.'}
    $request=Join-Path ([IO.Path]::GetTempPath()) ('SplitHaul-rename-'+[guid]::NewGuid().ToString('N')+'.json')
    $result=$request+'.result'
    try{
        [IO.File]::WriteAllText($request,(@{action='prepare_mod_pack_rename';game=$Game;game_home=$homePath;output=$result} | ConvertTo-Json),$utf8)
        $null=& $reader $request
        if(![IO.File]::Exists($result)){throw 'The profile migration helper did not return a result.'}
        $plan=[IO.File]::ReadAllText($result) | ConvertFrom-Json
        if(!$plan.ok){throw ('Pack upgrade stopped: '+$plan.error)}
        foreach($file in $plan.files){
            if($file.relative -cnotmatch '^(profiles|steam_profiles)/[a-fA-F0-9]+/(profile\.sii|save/[^/\\:]+/info\.sii)$' -or $file.relative.Contains('/../')){throw 'Invalid migration path.'}
            $path=Join-Path $homePath $file.relative
            if((Hash $path) -cne $file.original){throw 'A profile changed while preparing the pack upgrade.'}
            $change=StagePhysicsFile $path $file.text
            $changes.Add($change) | Out-Null
            if($change.original -cne $file.original){throw 'A profile changed while staging the pack upgrade.'}
        }
    }finally{
        foreach($path in @($request,$result,($request+'.partial'))){if([IO.File]::Exists($path)){[IO.File]::Delete($path)}}
    }
}
function PreparePhysicsProfiles($meta,[bool]$on,$changes){
    $statePath=Join-Path $homePath 'mod-backups/DispatchCompanion/physics-state.json'
    $saved=@{}
    if($physics -and $physics.enabled -and !(Test-Path -LiteralPath $statePath)){throw 'Physics restore state is missing. Restore its backup before changing this preset.'}
    if(Test-Path -LiteralPath $statePath){
        $state=Get-Content -LiteralPath $statePath -Raw | ConvertFrom-Json
        if($state.schema -ne 1 -or $state.game -cne $Game){throw 'Invalid saved physics restore state.'}
        foreach($record in $state.files){
            $null=PhysicsConfigPath $record.path
            if($saved.ContainsKey($record.path)){throw 'Duplicate physics restore record.'}
            $saved[$record.path]=$record
        }
    }
    if($on){
        foreach($kind in @('profiles','steam_profiles')){
            $folder=Join-Path $homePath $kind
            if(!(Test-Path -LiteralPath $folder)){continue}
            if((Get-Item -LiteralPath $folder).Attributes -band [IO.FileAttributes]::ReparsePoint){throw 'Physics settings cannot follow a profiles link.'}
            foreach($profile in Get-ChildItem -LiteralPath $folder -Directory){
                if($profile.Name -cnotmatch '^[a-fA-F0-9]+$'){continue}
                # Only existing game profiles; backups and arbitrary directories are excluded.
                if(!(Test-Path -LiteralPath (Join-Path $profile.FullName 'config.cfg'))){continue}
                foreach($file in @('config.cfg','config_local.cfg')){
                    $relative=$kind+'/'+$profile.Name+'/'+$file
                    $path=PhysicsConfigPath $relative
                    $text=if([IO.File]::Exists($path)){[IO.File]::ReadAllText($path)}else{''}
                    $previous=@{};$applied=@{}
                    foreach($property in $meta.settings.$file.PSObject.Properties){
                        $key=$property.Name;$value=[string]$property.Value
                        $current=ConfigValue $text $key
                        $previous[$key]=if($saved.ContainsKey($relative)){$saved[$relative].previous.$key}else{$current}
                        $applied[$key]=$value
                        $text=SetConfigValue $text $key $value
                    }
                    $saved[$relative]=[pscustomobject]@{path=$relative;previous=$previous;applied=$applied}
                    $changes.Add((StagePhysicsFile $path $text)) | Out-Null
                }
            }
        }
    }else{
        foreach($record in $saved.Values){
            $path=PhysicsConfigPath $record.path
            if(![IO.File]::Exists($path)){continue}
            $text=[IO.File]::ReadAllText($path)
            $file=[IO.Path]::GetFileName($path)
            foreach($property in $meta.settings.$file.PSObject.Properties){
                $key=$property.Name
                # Preserve a manual change made since enabling; restore only our own values.
                if((ConfigValue $text $key) -ceq [string]$record.applied.$key){$text=SetConfigValue $text $key $record.previous.$key}
            }
            $changes.Add((StagePhysicsFile $path $text)) | Out-Null
        }
        $saved=@{}
    }
    $json=@{schema=1;game=$Game;enabled=$on;files=@($saved.Values)} | ConvertTo-Json -Depth 10
    $changes.Add((StagePhysicsFile $statePath $json)) | Out-Null
}
try {
    if($previousPresent -and (Test-Path -LiteralPath (Join-Path $homePath ('mod\'+$filename)))){throw 'Both the old and renamed GT packs are installed. Move one outside the mod folder before continuing; no files were changed.'}
    if($Action -eq 'Inspect'){
        $meta=if(Test-Path -LiteralPath $target){Metadata $target}else{$null}
        $daily=if(Test-Path -LiteralPath $target){DailyMetadata $target}else{$null}
        $physics=if(Test-Path -LiteralPath $target){PhysicsMetadata $target}else{$null}
        Reply @{ok=$true;available=($null -ne $meta);enabled=($null -ne $meta -and $meta.enabled);legacy=(LegacyActive);home=$homePath;traffic_available=($null -ne $daily);traffic_live=($daily -and $daily.schema -eq 2);traffic_level=(DailyLevel $daily);traffic_legacy=(DailyLegacyActive);physics_available=($null -ne $physics);physics_enabled=($physics -and $physics.enabled)}
        exit 0
    }
    if($Action -eq 'Traffic' -and (Test-Path -LiteralPath $target)){
        $daily=DailyMetadata $target
        if($daily -and $daily.schema -eq 2){
            $running=@(Get-Process -ErrorAction Stop | Where-Object {$_.ProcessName -ieq $processName})
            if($running.Count){
                if($running.Count -ne 1){throw ('Multiple '+$Game+' instances are running.')}
                $status=Get-Content -LiteralPath (Join-Path (TrafficFolder) 'traffic_status.json') -Raw | ConvertFrom-Json
                $now=[DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds()
                if($status.schema -ne 1 -or $status.game -cne $gameId -or $status.pid -ne $running[0].Id -or !$status.available -or $status.updated_utc_ms -gt $now+5000 -or $now-$status.updated_utc_ms -gt 8000){throw 'Load your profile with the updated GT Telemetry plugin before changing traffic live.'}
            }
            $pref=SaveTrafficPreference $Traffic
            Reply @{ok=$true;traffic_available=$true;traffic_live=$true;traffic_level=$pref.level;traffic_revision=$pref.revision;pending=($running.Count -gt 0);next_launch=($running.Count -eq 0)}
            exit 0
        }
    }
    Closed
    if(!(Test-Path -LiteralPath (Join-Path $homePath 'config.cfg'))){throw 'Choose a game data folder containing config.cfg.'}
    $meta=$null
    if(Test-Path -LiteralPath $installed){
        try{$meta=Metadata $installed}catch{if($Action -ne 'Install' -or $previousPresent){throw}}
    }
    $hasLegacy=LegacyActive
    $daily=$null
    if(Test-Path -LiteralPath $installed){
        try{$daily=DailyMetadata $installed}catch{if($Action -ne 'Install' -or $previousPresent){throw}}
    }
    $hasDailyLegacy=DailyLegacyActive
    $physics=$null
    if(Test-Path -LiteralPath $installed){
        try{$physics=PhysicsMetadata $installed}catch{if($Action -ne 'Install' -or $meta -or $previousPresent){throw}}
    }
    $physicsOn=($physics -and $physics.enabled)
    $level=$null
    if($Action -eq 'Install'){
        if(!$Source -or !(Test-Path -LiteralPath $Source)){throw 'Missing installation source.'}
        if(!(Metadata $Source)){throw 'Installation source does not contain the optional heavy traffic feature.'}
        # Existing embedded choice wins. First migration preserves standalone usage.
        $enabled=if($meta){[bool]$meta.enabled}else{$hasLegacy}
        $inputPath=[IO.Path]::GetFullPath($Source)
        $sourceDaily=DailyMetadata $Source
        $sourcePhysics=PhysicsMetadata $Source
        if($physics -and !$sourcePhysics){throw 'Install source would lose the physics feature.'}
        if($sourceDaily){$level=if($daily){DailyLevel $daily}else{'Heavy'}}
        elseif($daily -or $hasDailyLegacy){throw 'Install source would lose the daily traffic feature.'}
    }else{
        if(!$meta){throw 'Install the current GT mod before changing heavy-cargo traffic.'}
        $enabled=if($Action -in @('Traffic','Physics')){$meta.enabled}else{$State -eq 'On'};$inputPath=$target
        if($Action -eq 'Physics'){
            if(!$physics){throw 'Install the updated GT mod to use Elisium physics.'}
            $physicsOn=$State -eq 'On'
        }
        if($Action -eq 'Traffic'){
            if(!$daily){throw 'Install the updated GT mod to change traffic.'}
            $level=$Traffic
        }elseif($daily){$level=DailyLevel $daily}
    }
    [IO.Directory]::CreateDirectory((Split-Path $target)) | Out-Null
    $stage=$target+'.'+[guid]::NewGuid().ToString('N')+'.tmp'
    $legacyStage=$legacy+'.'+[guid]::NewGuid().ToString('N')+'.tmp'
    $dailyStage=$dailyLegacy+'.'+[guid]::NewGuid().ToString('N')+'.tmp'
    $originalHash=if(Test-Path -LiteralPath $target){Hash $target}else{''}
    $oldBackup='';$legacyBackup='';$legacyChanged=$false;$mainChanged=$false
    $dailyBackup='';$dailyChanged=$false
    $packBackup='';$packRemoved=$false
    $physicsChanges=New-Object 'Collections.Generic.List[object]'
    try{
        if($Action -eq 'Install'){
            PreparePackMigration $physicsChanges
            if($previousPresent){$packBackup=Backup $previousPack}
        }
        [IO.File]::Copy($inputPath,$stage,$false)
        Configure $stage $enabled
        if($level){ConfigureDaily $stage $level}
        $stagedPhysics=PhysicsMetadata $stage
        if($stagedPhysics){ConfigurePhysics $stage $physicsOn}
        if($Action -eq 'Physics' -or ($Action -eq 'Install' -and $physicsOn)){
            PreparePhysicsProfiles $stagedPhysics $physicsOn $physicsChanges
        }
        $stageHash=Hash $stage
        if($hasDailyLegacy -and $level){
            $dailyBackup=Backup $dailyLegacy
            $zip=[IO.Compression.ZipFile]::Open($dailyStage,[IO.Compression.ZipArchiveMode]::Create)
            try{
                Put $zip 'manifest.sii' ("SiiNunit`n{`nmod_package : .gt_traffic`n{`n package_version: `"1.0-migrated`"`n display_name: `"GT Daily Traffic (now in main mod)`"`n author: `"Grumpyman Trucking`"`n category[]: `"other`"`n description_file: `"mod_description.txt`"`n}`n}`n")
                Put $zip 'mod_description.txt' 'Daily traffic is now in the main GT ETS2 mod. Choose Off, Light, Medium or Heavy in SplitHaul Options. This entry contains no game definitions and may be disabled.'
            }finally{$zip.Dispose()}
        }
        if($hasLegacy){
            $legacyBackup=Backup $legacy
            $zip=[IO.Compression.ZipFile]::Open($legacyStage,[IO.Compression.ZipArchiveMode]::Create)
            try{
                Put $zip 'manifest.sii' ("SiiNunit`n{`nmod_package : .package_name`n{`n package_version: `"1.0-migrated`"`n display_name: `"GT Heavy Cargo Traffic - $Game (now in main mod)`"`n author: `"Grumpyman`"`n category[]: `"ai_traffic`"`n description_file: `"mod_description.txt`"`n}`n}`n")
                Put $zip 'mod_description.txt' 'Traffic is now controlled in SplitHaul Options through the main GT mod. This compatibility entry has no game definitions; it keeps existing profile mod lists valid.'
            }finally{$zip.Dispose()}
        }
        if($originalHash -ne $stageHash){$oldBackup=Backup $target}
        foreach($change in $physicsChanges){if($change.original -and $change.original -ne $change.expected){$change.backup=Backup $change.path}}
        Closed
        $currentHash=if(Test-Path -LiteralPath $target){Hash $target}else{''}
        if($currentHash -ne $originalHash){throw 'The installed mod changed during this operation. Retry after the other update finishes.'}
        foreach($change in $physicsChanges){
            $current=if([IO.File]::Exists($change.path)){Hash $change.path}else{''}
            if($current -ne $change.original){throw 'A profile changed while preparing the mod update. No changes were applied.'}
        }
        if($hasLegacy){
            if((Hash $legacy) -ne (Hash $legacyBackup)){throw 'The standalone mod changed during this operation.'}
            Replace $legacyStage $legacy;$legacyChanged=$true
        }
        if($dailyBackup){
            if((Hash $dailyLegacy) -ne (Hash $dailyBackup)){throw 'The standalone daily traffic mod changed during this operation.'}
            Replace $dailyStage $dailyLegacy;$dailyChanged=$true
        }
        if($originalHash -ne $stageHash){
            Closed
            Replace $stage $target;$mainChanged=$true
        }
        if((Hash $target) -ne $stageHash){throw 'Installed mod verification failed.'}
        foreach($change in $physicsChanges){
            if($change.original -eq $change.expected){continue}
            Closed
            $current=if([IO.File]::Exists($change.path)){Hash $change.path}else{''}
            if($current -ne $change.original){throw 'A profile changed during the mod update.'}
            Replace $change.stage $change.path;$change.changed=$true
            if((Hash $change.path) -ne $change.expected){throw 'Profile update verification failed.'}
        }
        if($level -and (DailyMetadata $target).schema -eq 2){
            $pref=TrafficPreference
            if(!$pref -or $pref.level -cne $level){$null=SaveTrafficPreference $level}
        }
        if($packBackup){
            Closed
            if((Hash $previousPack) -cne (Hash $packBackup)){throw 'The old pack changed during the upgrade.'}
            [IO.File]::Delete($previousPack);$packRemoved=$true
        }
    }catch{
        foreach($change in $physicsChanges){
            if($change.changed){if($change.backup){[IO.File]::Copy($change.backup,$change.path,$true)}else{[IO.File]::Delete($change.path)}}
        }
        # Restore only this transaction's files, including renamed mod references.
        if($packRemoved){[IO.File]::Copy($packBackup,$previousPack,$true)}
        if($mainChanged){if($oldBackup){[IO.File]::Copy($oldBackup,$target,$true)}else{[IO.File]::Delete($target)}}
        if($legacyChanged){[IO.File]::Copy($legacyBackup,$legacy,$true)}
        if($dailyChanged){[IO.File]::Copy($dailyBackup,$dailyLegacy,$true)}
        throw
    }finally{
        foreach($change in $physicsChanges){if([IO.File]::Exists($change.stage)){[IO.File]::Delete($change.stage)}}
        foreach($temp in @($stage,$legacyStage,$dailyStage)){if([IO.File]::Exists($temp)){[IO.File]::Delete($temp)}}
    }
    Reply @{ok=$true;available=$true;enabled=$enabled;legacy=$false;home=$homePath;next_launch=$true;traffic_available=($null -ne $level);traffic_level=$level;traffic_legacy=$false;physics_available=($null -ne $stagedPhysics);physics_enabled=[bool]$physicsOn}
}catch{
    Reply @{ok=$false;error=$_.Exception.Message}
    exit 1
}
