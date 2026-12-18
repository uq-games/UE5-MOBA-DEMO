# Fresh UE registry traversal, then the UnrealPak directory index of the actual staged containers.
[CmdletBinding()]
param([string]$Engine='G:\Program Files\Epic Games\UE_5.9\Engine')
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot/..").Path
$out=Join-Path $root 'Saved\Phase20_Verification'
$paks=Join-Path $root 'Saved\Phase20_Builds\Client\Windows\MobaDemo\Content\Paks'
$scriptFile=(Resolve-Path -LiteralPath "$PSScriptRoot\Check20CookRoots.py").Path.Replace('\','/')
$log=Join-Path $out 'CookRoots.log'
$editorArgs='"'+$root+'\MobaDemo.uproject" -run=pythonscript -script="'+$scriptFile+'" -nullrhi -unattended -NoP4 -nosound -nosplash -NoLiveCoding -abslog="'+$log+'"'
$probe=Start-Process -FilePath "$Engine\Binaries\Win64\UnrealEditor-Cmd.exe" -ArgumentList $editorArgs -WindowStyle Hidden -PassThru
$probe.WaitForExit()
if ($probe.ExitCode -or !(Select-String -LiteralPath $log -SimpleMatch 'PHASE20 COOK ROOTS PASS' -Quiet) -or
    (Select-String -LiteralPath $log -Pattern 'Ensure condition failed|: Error:|Fatal error:' -Quiet)){
    throw "Asset registry preflight failed. See $log"
}
$log=Join-Path $out 'IoStore.log'
$csv=Join-Path $out 'IoStore.csv'
$started=Get-Date
$pakArgs='-ListContainer="'+$paks+'\*.utoc" -Csv="'+$csv+'" -abslog="'+$log+'" -unattended'
$probe=Start-Process -FilePath "$Engine\Binaries\Win64\UnrealPak.exe" -ArgumentList $pakArgs -WindowStyle Hidden -PassThru
$probe.WaitForExit()
if ($probe.ExitCode -or !(Test-Path -LiteralPath $csv) -or (Get-Item -LiteralPath $csv).LastWriteTime -lt $started -or
    (Select-String -LiteralPath $log -Pattern 'Failed to read container|: Error:|Fatal error:' -Quiet)){
    throw "Unable to inspect the staged IoStore containers. See $log"
}
& python "$PSScriptRoot/PackagedGate20.py" --inventory
if ($LASTEXITCODE) {throw 'The staged build did not match its registry manifest'}
