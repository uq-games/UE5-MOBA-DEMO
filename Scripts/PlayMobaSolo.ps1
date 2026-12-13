[CmdletBinding()]
param([ValidateSet("LiuEr","Hainuo","Milady")][string]$Hero,
      [ValidateSet("LiuEr","Hainuo","Milady")][string]$Enemy,
      [switch]$Verify)
$ErrorActionPreference="Stop"
$root=(Resolve-Path -LiteralPath "$PSScriptRoot/..").Path
$editor="G:\Program Files\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
$map="/Game/Assets/Maps/L_Mojia1v1?Bot=1"
if ($Hero) { $map+="?BlueHero=$Hero" } else { $map+="?Draft=1" }
if ($Enemy) { $map+="?EnemyHero=$Enemy" }
# The f suffix requests fullscreen at the specified resolution, even on larger borderless desktops.
$launch=@(
    ('"'+$root+'\MobaDemo.uproject"'),$map,"-game","-fullscreen","-Res=1920x1080f","-ForceRes",
    "-NoSplash","-NoP4","-NoLiveCoding")
if ($Verify) {
    $out="$root\Saved\Phase10_Verification"
    New-Item -ItemType Directory -Force -Path $out | Out-Null
    $mode=if ($Hero) { "Direct" } else { "Draft" }
    $log="$out\Solo$mode.log"
    $launch+=@('-MobaSoloSmoke','-ExecCmds="Moba.VerifySolo"',('-abslog="'+$log+'"'))
    $started=Get-Date
    $game=Start-Process -FilePath $editor -WorkingDirectory $root -ArgumentList $launch -PassThru
    if (!$game.WaitForExit(180000)) { throw "Solo verification timed out. See $log" }
    $result=Select-String -LiteralPath $log -Pattern 'SOLO PASS player=(\w+) enemy=(\w+) fullscreen 1920x1080'
    if ($game.ExitCode -or !$result) { throw "Solo verification failed. See $log" }
    $ids=$result.Matches[0].Groups
    if (($Hero -and $Hero -ne $ids[1].Value) -or ($Enemy -and $Enemy -ne $ids[2].Value)) {
        throw "Unexpected matchup. See $log"
    }
    $shots=@("Solo$mode")
    if (!$Hero) { $shots+='SoloSelection' }
    foreach ($name in $shots) {
        $shot=Get-Item -LiteralPath "$out\$name.png"
        if ($shot.LastWriteTime -lt $started -or $shot.Length -lt 50000) { throw "Missing fresh $name" }
    }
    Write-Output $result.Line
} else {
    Start-Process -FilePath $editor -WorkingDirectory $root -ArgumentList $launch
}
