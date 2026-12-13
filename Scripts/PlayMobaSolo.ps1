[CmdletBinding()]
param([ValidateSet("LiuEr","Hainuo","Milady")][string]$Hero,
      [ValidateSet("LiuEr","Hainuo","Milady")][string]$Enemy)
$ErrorActionPreference="Stop"
$root=(Resolve-Path -LiteralPath "$PSScriptRoot/..").Path
$editor="G:\Program Files\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
$map="/Game/Assets/Maps/L_Mojia1v1?Bot=1"
if ($Hero) { $map+="?BlueHero=$Hero" } else { $map+="?Draft=1" }
if ($Enemy) { $map+="?EnemyHero=$Enemy" }
# This is an interactive game window. Do not pass -RenderOffscreen or -nosound.
Start-Process -FilePath $editor -WorkingDirectory $root -ArgumentList @(
    ('"'+$root+'\MobaDemo.uproject"'),$map,"-game","-fullscreen","-ResX=1920","-ResY=1080",
    "-NoSplash","-NoP4","-NoLiveCoding")
