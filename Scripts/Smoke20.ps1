# Test the actual staged executables. Run from PowerShell after Package20.ps1.
[CmdletBinding()]
param(
    [string]$Engine='G:\Program Files\Epic Games\UE_5.9\Engine',
    [ValidateRange(1024,65000)][int]$Port=7777,
    [ValidateSet('All','Standalone','Solo','Listen','Dedicated')][string]$Suite='All'
)
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot/..").Path
$builds=Join-Path $root 'Saved\Phase20_Builds'
$verify=Join-Path $root 'Saved\Phase20_Verification'
$logs=Join-Path $verify 'Packaged'
$stamp=Get-Date -Format 'yyyyMMdd-HHmmssfff'
$prior=Join-Path $root "Saved\ReleaseWork\Phase20History\Smoke$stamp"
$client=(Resolve-Path -LiteralPath (Join-Path $builds 'Client\Windows\MobaDemo\Binaries\Win64\MobaDemo.exe')).Path
$native=Join-Path $builds 'Server\WindowsServer\MobaDemo\Binaries\Win64\MobaDemoServer.exe'
$editor=Join-Path $Engine 'Binaries\Win64\UnrealEditor.exe'
$project=Join-Path $root 'MobaDemo.uproject'
$arena='/Game/Assets/Maps/L_Mojia1v1'
$address="127.0.0.1:$Port"
$noServer=Select-String -LiteralPath (Join-Path $verify 'PackageServer.log') -Pattern '^UNSUPPORTED_SERVER_TARGET UBT=' -Quiet
$active=[Collections.Generic.List[object]]::new()
$records=[Collections.Generic.List[object]]::new()
$baseOptions='-unattended -nosplash -NoSteam -NoP4 -NoLiveCoding -ForceLogFlush -MobaPackageSmoke -MobaSmokeSync'
$renderOptions='-RenderOffscreen -windowed -ResX=1920 -ResY=1080 -AudioMixer -LogCmds="LogSkinnedMeshComp Verbose,LogParticles Verbose,LogTemp Verbose" -ExecCmds="t.MaxFPS 60,t.IdleWhenNotForeground 0"'
$serverOptions="-server -nullrhi -nosound -MULTIHOME=127.0.0.1 -port=$Port"

function Start-MobaProbe {
    param([string]$Role,[string]$Binary,[string]$Options)
    $log=Join-Path $caseDir "$Role.log"
    $userDir=Join-Path $builds "SmokeUsers\$stamp\$case\$Role"
    New-Item -ItemType Directory -Force -Path $userDir | Out-Null
    $common=if($case -eq 'Solo'){$baseOptions.Replace(' -MobaPackageSmoke -MobaSmokeSync','')}else{$baseOptions}
    $arguments=$Options+' '+$common+' -UserDir="'+$userDir+'" -abslog="'+$log+'"'
    $process=Start-Process -FilePath $Binary -WorkingDirectory (Split-Path $Binary) -ArgumentList $arguments -WindowStyle Hidden -PassThru
    $record=[pscustomobject]@{case=$case;role=$Role;pid=$process.Id;binary=$Binary;arguments=$arguments;log="$case/$Role.log"
        started=$process.StartTime.ToUniversalTime().ToString('o');code=$null;ended=$null}
    $records.Add($record)
    $active.Add([pscustomobject]@{process=$process;log=$log;record=$record;userDir=$userDir})
    Write-Host "[$case] $Role PID $($process.Id)"
}

function Wait-MobaListen {
    $listener=$active[0]
    $limit=[DateTime]::UtcNow.AddSeconds(180)
    while ([DateTime]::UtcNow -lt $limit){
        if ($listener.process.HasExited){throw "Host exited before listening. See $($listener.log)"}
        if ((Test-Path -LiteralPath $listener.log) -and
            (Select-String -LiteralPath $listener.log -SimpleMatch "listening on port $Port" -Quiet)){
            $socket=Get-NetUDPEndpoint -OwningProcess $listener.process.Id -LocalPort $Port -ErrorAction SilentlyContinue
            if ($socket){
                Write-Host "[$case] UDP $($socket.LocalAddress):$Port PID $($listener.process.Id)"
                $listener.record | Add-Member NoteProperty socket "$($socket.LocalAddress):$Port"
                return
            }
        }
        Start-Sleep -Milliseconds 240
    }
    throw "Listen timeout. See $($listener.log)"
}

function Wait-MobaExit {
    $limit=[DateTime]::UtcNow.AddSeconds(270)
    if ($case -in 'Listen','Dedicated'){
        # A peer disconnect invalidates the other client's 1v1 roster. Release both only when all are ready.
        $pending=@($active)
        while ($pending.Count -and [DateTime]::UtcNow -lt $limit){
            $pending=@($pending | Where-Object {
                if ((Test-Path -LiteralPath $_.log) -and
                    (Select-String -LiteralPath $_.log -SimpleMatch 'SMOKE20 PASS stable=' -Quiet)){
                    return $false
                }
                if ($_.process.HasExited) {throw "Unexpected early exit. See $($_.log)"}
                return $true
            })
            if ($pending.Count) {Start-Sleep -Milliseconds 350}
        }
        if ($pending.Count){throw "Not all peers completed. See $caseDir"}
        foreach ($entry in $active){
            if ($entry.record.role -like 'Client*'){
                $release=Join-Path $entry.userDir 'Saved\MobaSmoke.Release'
                [IO.File]::WriteAllText($release,$stamp)
            }
        }
    }
    foreach ($entry in $active) {
        $left=[Math]::Max(0,($limit-[DateTime]::UtcNow).TotalMilliseconds)
        if (!$entry.process.WaitForExit([int]$left)){throw "Exit timeout. See $($entry.log)"}
        $entry.record.code=$entry.process.ExitCode
        $entry.record.ended=$entry.process.ExitTime.ToUniversalTime().ToString('o')
        if ($entry.process.ExitCode -ne 0){throw "Exit code $($entry.process.ExitCode). See $($entry.log)"}
        $frame=Select-String -LiteralPath $entry.log -Pattern 'SMOKE20 FRAME (.+)$' | Select-Object -Last 1
        if ($frame) {
            $path=[IO.Path]::GetFullPath($frame.Matches[0].Groups[1].Value)
            if (!$path.StartsWith($entry.userDir+'\',[StringComparison]::OrdinalIgnoreCase) -or
                [IO.Path]::GetFileName($path) -ne 'MobaPackageSmoke.png'){
                throw "Unexpected screenshot location $path"
            }
            Copy-Item -LiteralPath $path -Destination (Join-Path $caseDir "$($entry.record.role).png")
        }
        Select-String -LiteralPath $entry.log -Pattern 'SMOKE20 (STANDALONE|READY|ASSETS|DRAW|PASS|DRAINED)' |
            ForEach-Object {Write-Host ($_.Line -replace '^.*SMOKE20 ','')}
    }
}

function Invoke-MobaMatch {
    param([string]$case)
    $caseDir=Join-Path $logs $case
    if (Test-Path -LiteralPath $caseDir) {
        $resolved=(Resolve-Path -LiteralPath $caseDir).Path
        if ($resolved -ne $caseDir -or (Get-Item -LiteralPath $caseDir).Attributes -band [IO.FileAttributes]::ReparsePoint){
            throw "Unexpected log location $resolved"
        }
        New-Item -ItemType Directory -Force -Path $prior | Out-Null
        Move-Item -LiteralPath $resolved -Destination (Join-Path $prior $case)
    }
    New-Item -ItemType Directory -Force -Path $caseDir | Out-Null
    if (Get-NetUDPEndpoint -LocalPort $Port -ErrorAction SilentlyContinue){throw "UDP $Port already in use"}
    $active.Clear()
    try {
        if ($case -eq 'Standalone'){
            # The installed Game target may parse -server but open an ordinary standalone world.
            Start-MobaProbe 'GameFlag' $client "$arena $serverOptions"
        } elseif ($case -eq 'Solo'){
            # Ordinary gameplay without the diagnostics ticker. Let the first waves meet and the bot cast.
            $url=$arena+'?Bot=1?BlueHero=LiuEr?EnemyHero=Hainuo'
            $play=$renderOptions.Replace('t.MaxFPS 60','t.MaxFPS 45,FX.ParticleSystemPool.Enable,r.PSOPrecache.ProxyCreationStrategy')
            Start-MobaProbe 'SoloBot' $client "$url -Seconds=35 $play"
        } else {
            if ($case -eq 'Listen'){
                $url=$arena+'?listen?SkipHeroSelect=1?BlueHero=LiuEr?RedHero=Milady'
                Start-MobaProbe 'Host' $client "$url -MULTIHOME=127.0.0.1 -port=$Port $renderOptions"
            } else {
                $url=$arena+'?SkipHeroSelect=1?BlueHero=Hainuo?RedHero=LiuEr'
                if ($noServer) {
                    Start-MobaProbe 'EditorServer' $editor ('"'+$project+'" '+$url+' '+$serverOptions)
                } else {
                    Start-MobaProbe 'Server' $native "$url $serverOptions"
                }
            }
            Wait-MobaListen
            Start-MobaProbe 'Client1' $client "$address $renderOptions"
            if ($case -eq 'Dedicated'){Start-MobaProbe 'Client2' $client "$address $renderOptions"}
        }
        Wait-MobaExit
    } finally {
        foreach ($entry in $active){
            # Only a timeout/failure can reach this fallback. Never match unrelated processes by name.
            if (!$entry.process.HasExited){
                $entry.process.Kill()
                $entry.process.WaitForExit(15000) | Out-Null
                $entry.record | Add-Member NoteProperty forced $true
            }
            $entry.process.Dispose()
        }
        $active.Clear()
        ConvertTo-Json -InputObject @($records | Where-Object case -eq $case) -Depth 4 |
            Out-File (Join-Path $caseDir 'processes.json') -Encoding utf8
    }
}

$cases=if ($Suite -ne 'All'){@($Suite)}elseif ($noServer){@('Standalone','Solo','Listen','Dedicated')}else{@('Solo','Listen','Dedicated')}
foreach ($case in $cases){Invoke-MobaMatch $case}
& python "$PSScriptRoot/PackagedGate20.py" --suite $Suite
if ($LASTEXITCODE){throw "Packaged $Suite evidence failed"}
