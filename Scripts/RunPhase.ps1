param([string]$Phase="3B",[string]$Action="Build",[string]$Script="")
$ErrorActionPreference="Stop"
Set-Location "$PSScriptRoot/.."
$root=(Get-Location).Path
$engine="G:\Program Files\Epic Games\UE_5.9\Engine"
$out="$root\Saved\Phase$($Phase)_Verification"
New-Item -ItemType Directory -Force -Path $out | Out-Null
$project="$root\MobaDemo.uproject"
if ($Action -eq 'Build'){
 if(Get-CimInstance Win32_Process -Filter "Name='UnrealEditor.exe'" | Where-Object {$_.CommandLine -match 'MobaDemo.uproject'}){throw "Close MobaDemo editor before build"}
 & "$engine\Build\BatchFiles\Build.bat" MobaDemoEditor Win64 Development "-Project=$project" -WaitMutex -NoHotReloadFromIDE 2>&1 | Tee-Object "$out\EditorBuild.log"
 if ($LASTEXITCODE -or (Select-String -Path "$out\EditorBuild.log" -Pattern "C4996|deprecated|弃用")){throw 'Build gate failed'}
} else {
 $scriptPath=(Resolve-Path $Script).Path.Replace('\','/')
 $argsUE=@('"' + $project + '" /Game/Assets/Maps/L_Mojia1v1 -ExecutePythonScript="' + $scriptPath + '" -unattended -NoSplash -nosound -NoP4 -NoLiveCoding -RenderOffscreen -ResX=1280 -ResY=720 -ModelContextProtocolPort=18766 -abslog="' + $out + '\' + $Action + '.log"')
 if ($Phase -eq '10' -and ($scriptPath.EndsWith('/AssembleCombatFX.py') -or $scriptPath.EndsWith('/Assemble10Final.py'))) {
  $argsUE += '-MobaDomainOnly'
 }
 if ($scriptPath.EndsWith('/Test8VFX.py') -or $scriptPath.EndsWith('/Test9.py') -or $scriptPath.EndsWith('/Test10Marks.py')) {
  $argsUE=$argsUE.Replace('-ResX=1280 -ResY=720','-ResX=1920 -ResY=1080')
 }
 if ($scriptPath.EndsWith('/TestEditorStartup.py')) {
  $argsUE += '-language=zh-CN -locale=zh-CN -LogCmds="LogAutomationTest Log"'
 }
 $editor=Start-Process "$engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList $argsUE -WindowStyle Hidden -PassThru
 # Wait for this editor alone. Trace services may be shared across projects.
 $editor.WaitForExit()
 # Editor exit code alone does not reflect failing startup smoke tests.
 if (Select-String -LiteralPath "$out\$Action.log" -SimpleMatch 'LogAutomationTest: Error:' -Quiet) {
  throw "Automation test failed. See $out\$Action.log"
 }
 if ($scriptPath.EndsWith('/Test9.py') -and !(Select-String -LiteralPath "$out\$Action.log" -SimpleMatch 'PHASE9 SHOWCASE PASS 12/12')) {throw "Phase 9 checks or gallery failed"}
 if ($scriptPath.EndsWith('/Test10Marks.py') -and !(Select-String -LiteralPath "$out\$Action.log" -SimpleMatch 'PHASE10 MARKS PASS 5/5')) {throw "Phase 10 checks or gallery failed"}
 if ($scriptPath.EndsWith('/Test10Core.py') -and !(Select-String -LiteralPath "$out\$Action.log" -SimpleMatch 'PHASE10 CORE PASS 7/7')) {throw "Phase 10 core regression failed"}
 if ($scriptPath.EndsWith('/TestEditorStartup.py')) {
  foreach ($marker in @('LogAutomationTest: FUnifiedErrorTest_CreateErrorMessage:',
                        'LogAutomationTest: FUnifiedErrorTest_CreateErrorMessageWithContext:',
                        'LogAutomationTest: FStructuredLogFormatTest:', 'LogPython: EDITOR STARTUP PASS')) {
   if (!(Select-String -LiteralPath "$out\$Action.log" -SimpleMatch $marker -Quiet)) {
    throw "Missing startup verification marker $marker"
   }
  }
 }
 if ($scriptPath.EndsWith('/Assemble10Final.py') -and !(Select-String -LiteralPath "$out\$Action.log" -SimpleMatch 'PHASE10 ASSEMBLY PASS')) { throw 'Incomplete Phase 10 assembly' }
 if ($scriptPath -match '/Assemble10.*\.py$') {
  if (Select-String -LiteralPath "$out\$Action.log" -Pattern 'Failed to compile Material /Game/Blueprints/|: Error:' -Quiet) {
   throw "Asset compile failed. See $out\$Action.log"
  }
 }
 if ($editor.ExitCode) {throw "Editor failed $($editor.ExitCode)"}
 if ($scriptPath.EndsWith('/TestKeyboard.py') -and !(Select-String -LiteralPath "$out\$Action.log" -SimpleMatch 'LogPython: KEYBOARD PASS')) {
  throw "Keyboard mapping or gameplay check failed. See $out\$Action.log"
 }
 if ($scriptPath.EndsWith('/Test8VFX.py') -and !(Select-String -LiteralPath "$out\$Action.log" -SimpleMatch 'PHASE8 GALLERY PASS 16/16')) {
  throw "Gallery assertions or screenshot capture failed. See $out\$Action.log"
 }
}
