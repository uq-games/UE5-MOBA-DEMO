# Open the 1v1 arena interactively without changing the project's L_Basic startup map.
param([string]$EngineRoot = 'G:\Program Files\Epic Games\UE_5.9\Engine')
$ErrorActionPreference = 'Stop'
$editor = (Resolve-Path -LiteralPath (Join-Path $EngineRoot 'Binaries\Win64\UnrealEditor.exe')).Path
$project = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..\MobaDemo.uproject')).Path
& $editor $project '/Game/Assets/Maps/L_Mojia1v1'
