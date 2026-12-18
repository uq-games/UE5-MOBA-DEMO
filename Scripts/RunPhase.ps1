param(
 [string]$Phase="3B",
 [string]$Action="Build",
 [string]$Script="",
 [string]$Engine='G:\Program Files\Epic Games\UE_5.9\Engine'
)
$ErrorActionPreference="Stop"
Set-Location "$PSScriptRoot/.."
$root=(Get-Location).Path
$engine=(Resolve-Path -LiteralPath $Engine).Path
$out="$root\Saved\Phase$($Phase)_Verification"
New-Item -ItemType Directory -Force -Path $out | Out-Null
$project="$root\MobaDemo.uproject"
if ($Action -eq 'Build'){
 if(Get-CimInstance Win32_Process -Filter "Name='UnrealEditor.exe'" | Where-Object {$_.CommandLine -match 'MobaDemo.uproject'}){throw "Close MobaDemo editor before build"}
 & "$engine\Build\BatchFiles\Build.bat" MobaDemoEditor Win64 Development "-Project=$project" -WaitMutex -NoHotReloadFromIDE 2>&1 | Tee-Object "$out\EditorBuild.log"
 if ($LASTEXITCODE -or (Select-String -Path "$out\EditorBuild.log" -Pattern "C4996|deprecated|弃用|\berror( [A-Z]+\d+)?:")){throw 'Build gate failed'}
} else {
 $scriptPath=(Resolve-Path $Script).Path.Replace('\','/')
 $argsUE=@('"' + $project + '" /Game/Assets/Maps/L_Mojia1v1 -ExecutePythonScript="' + $scriptPath + '" -unattended -NoSplash -nosound -NoP4 -NoLiveCoding -RenderOffscreen -ResX=1280 -ResY=720 -ModelContextProtocolPort=18766 -abslog="' + $out + '\' + $Action + '.log"')
 if ($scriptPath.EndsWith('/Test20Metrics.py')) {
  $argsUE=$argsUE.Replace('-nosound','-AudioMixer')
 }
 if ($scriptPath.EndsWith('/Test15AudioAndCloth.py')) {
  $argsUE=$argsUE.Replace('-nosound','-AudioMixer -LogCmds="LogTemp Verbose"').Replace('-ResX=1280 -ResY=720','-ResX=1920 -ResY=1080')
 }
 if ($Phase -eq '10' -and ($scriptPath.EndsWith('/AssembleCombatFX.py') -or $scriptPath.EndsWith('/Assemble10Final.py'))) {
  $argsUE += '-MobaDomainOnly'
 }
 if ($scriptPath.EndsWith('/TestMobaUI.py') -or $scriptPath.EndsWith('/Test8VFX.py') -or $scriptPath.EndsWith('/Test9.py') -or $scriptPath.EndsWith('/Test10Marks.py') -or $scriptPath.EndsWith('/Test11Overhaul.py') -or $scriptPath.EndsWith('/Test12Polish.py')) {
  $argsUE=$argsUE.Replace('-ResX=1280 -ResY=720','-ResX=1920 -ResY=1080')
 }
 if ($scriptPath.EndsWith('/TestLiuErHitDecals.py') -or $scriptPath.EndsWith('/Test17AIBTPatienceCollision.py') -or $scriptPath.EndsWith('/Test16LiuErAnim.py') -or $scriptPath.EndsWith('/Test14ComboAINexus.py') -or $scriptPath.EndsWith('/Test13FeelAndVFX.py')) {
  $argsUE=$argsUE.Replace('-ResX=1280 -ResY=720','-ResX=1920 -ResY=1080')
 }
 if ($scriptPath.EndsWith('/TestLiuErHitDecals.py') -or $scriptPath.EndsWith('/Test17AIBTPatienceCollision.py') -or $scriptPath.EndsWith('/Test16LiuErAnim.py') -or $scriptPath.EndsWith('/Test14ComboAINexus.py') -or $scriptPath.EndsWith('/Test13FeelAndVFX.py') -or $scriptPath.EndsWith('/Test11Overhaul.py') -or $scriptPath.EndsWith('/Test12Polish.py')) {
  $argsUE = @($argsUE) + '-LogCmds="LogTemp Verbose"'
 }
 if ($scriptPath.EndsWith('/TestEditorStartup.py')) {
  $argsUE += '-language=zh-CN -locale=zh-CN -LogCmds="LogAutomationTest Log"'
 }
 if ($scriptPath -match '/Test(18|19|20).*\.py$') {
  $argsUE = @($argsUE.Replace('-ResX=1280 -ResY=720','-ResX=1920 -ResY=1080')) + '-LogCmds="LogTemp Verbose"'
 }
 $editor=Start-Process "$engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList $argsUE -WindowStyle Hidden -PassThru
 # Wait for this editor alone. Trace services may be shared across projects.
 $editor.WaitForExit()
 if ($scriptPath.EndsWith('/TestMobaUI.py') -or $scriptPath.EndsWith('/AlignMobaUI.py')) {
  $log="$out\$Action.log"
  $expected=if ($scriptPath.EndsWith('/TestMobaUI.py')) {'MOBA UI LAYOUT PASS 10/10'} else {'MOBA TYPOGRAPHY PASS 3/3'}
  if (!(Select-String -LiteralPath $log -SimpleMatch $expected -Quiet) -or
      (Select-String -LiteralPath $log -Pattern ': Error:|MOBA3 CHECK FAIL|Ensure condition failed|Blueprint Runtime Error' -Quiet)) {throw "UI check failed. See $log"}
 }
 if ($Phase -in @('14','15','16','16Staff','17','Hit','18','19','20')) {
  $log="$out\$Action.log"
  $expected=@{
   'Test20MovementRecovery.py'='PHASE20 MOVEMENT RECOVERY PASS 1/1'
   'Test20CueLife.py'='PHASE20 GUIDE PASS 3/3'
   'Test20ChainStress.py'='PHASE20 STRESS PASS 6/6'
   'Test20DelayedAck.py'='PHASE20 DELAY PASS 3/3'
   'Test20LaneHandoff.py'='PHASE20 LANE PASS 6/6'
   'Test20WeakNet.py'='PHASE20 WEAK PASS'
   'Check20CookRoots.py'='PHASE20 COOK ROOTS PASS'
   'Check20Architecture.py'='PHASE20 ARCHITECTURE BINDINGS PASS'
   'Bind20HeroUI.py'=$(if ($Action -eq 'BindHeroUI') {'PHASE20 HERO UI BIND PASS 3'} else {'PHASE20 HERO UI READBACK PASS 3'})
   'Test20Metrics.py'='PHASE20 METRICS PASS'
   'Test19WeaponLife.py'='PHASE19 WEAPON LIFETIME PASS'
   'Test19VisualOverhaul.py'='PHASE19 VISUAL PASS 24/24'
   'Inspect19Rigs.py'='PHASE19 PROFILE PASS'
   'Assemble19Impact.py'='PHASE19 IMPACT PASS 3/3'
   'Assemble19Slash.py'='PHASE19 SLASH PASS 12/12'
   'Assemble19Weapons.py'='PHASE19 ARMS PASS 3/3'
   'Assemble18WrapUp.py'=$(if ($Action -eq 'Readback18') {'PHASE18 READBACK PASS'} else {'PHASE18 ASSEMBLY PASS'})
   'Test18CraftRecoveryBotBT.py'='PHASE18 PIE PASS 6/6'
   'Assemble17AIAndUI.py'=$(if ($Action -eq 'Readback17') {'PHASE17 READBACK PASS'} else {'PHASE17 ASSEMBLY PASS'})
   'TestLiuErHitDecals.py'='HIT DECALS PASS'
   'Test17AIBTPatienceCollision.py'='PHASE17 PIE PASS 3/3'
   'BuildGoldenStaff.py'='STAFF ASSEMBLY PASS'
   'Inspect16WukongAnims.py'='PHASE16 PROFILE PASS'
   'Assemble12Anim.py'='PHASE16 FIT PASS 7/7'
   'Test16LiuErAnim.py'='PHASE16 ANIM PASS 7/7'
   'Assemble15Audio.py'='PHASE15 AUDIO BINDINGS PASS'
   'Test15AudioAndCloth.py'='PHASE15 PIE PASS 3/3'
   'Assemble14Combo.py'='PHASE14 COMBO PASS'
   'Assemble14Defense.py'='PHASE14 DEFENSE PASS Red'
   'Assemble12Indicators.py'='PHASE14 INDICATORS PASS 18/18'
   'build_mojia_1v1_map.py'='PHASE14 NAV PASS 46/46'
   'TestEditorStartup.py'='EDITOR STARTUP PASS'
   'Test14ComboAINexus.py'='PHASE14 COMBAT PASS 3/3'
   'Test13FeelAndVFX.py'='PHASE13 FEEL PASS 4/4'
   'Test12Polish.py'='PHASE12 POLISH PASS 5/5'
   'Test11Overhaul.py'='PHASE11 OVERHAUL PASS 7/7'
  }[[IO.Path]::GetFileName($scriptPath)]
  if ($expected -and !(Select-String -LiteralPath $log -SimpleMatch $expected -Quiet)) {throw "Missing $expected in $log"}
  if (Select-String -LiteralPath $log -Pattern 'Failed to compile Material|: Error:|MOBA3 CHECK FAIL|Ensure condition failed|Blueprint Runtime Error' -Quiet) {throw "Phase $Phase gate failed. See $log"}
 }
 if ($scriptPath.EndsWith('/Test20Metrics.py')) {
  python "$PSScriptRoot/MetricGate20.py" "$out/$Action.log"
  if ($LASTEXITCODE) {throw "Metrics did not match raw frame, channel or population data"}
 }
 if ($scriptPath.EndsWith('/Test20ChainStress.py')) {
  python "$PSScriptRoot/StressGate20.py" "$out/$Action.log"
  if ($LASTEXITCODE) {throw "Combo stress did not match the players and server"}
 }
 if ($scriptPath.EndsWith('/Test20MovementRecovery.py')) {
  python "$PSScriptRoot/WeakGate20.py" "$out/$Action.log" --saturation
  if ($LASTEXITCODE) {throw "Movement recovery did not match the lag step and correction history"}
 }
 if ($scriptPath.EndsWith('/Test20DelayedAck.py')) {
  python "$PSScriptRoot/WeakGate20.py" "$out/$Action.log" --delay
  if ($LASTEXITCODE) {throw "Delayed input did not match native dispatch and expiry events"}
 }
 if ($scriptPath.EndsWith('/Test20LaneHandoff.py')) {
  python "$PSScriptRoot/LaneGate20.py" "$out/$Action.log"
  if ($LASTEXITCODE) {throw "Lane activation or target history did not match the PIE worlds"}
 }
 if ($scriptPath.EndsWith('/Test20WeakNet.py')) {
  python "$PSScriptRoot/WeakGate20.py" "$out/$Action.log"
  if ($LASTEXITCODE) {throw "Weak network evidence does not match the running clients"}
 }
 if ($scriptPath.EndsWith('/TestLiuErHitDecals.py')) {
  python "$PSScriptRoot/VerifyHitDecals.py" "$out/$Action.log"
  if ($LASTEXITCODE) {throw "Unexpected green grid in contact frames"}
 }
 if ($scriptPath.EndsWith('/Test15AudioAndCloth.py')) {
  python "$PSScriptRoot/Verify15Voices.py" "$out/$Action.log"
  if ($LASTEXITCODE) {throw "Audio event verification failed"}
 }
 if ($Phase -eq '13') {
  $log="$out\$Action.log"
  $expected=@{
   'Assemble13Spear.py'='PHASE13 SPEAR PASS 2/2'
   'Assemble12Anim.py'='PHASE12 ANIM PASS 3/3'
   'Assemble12Indicators.py'='PHASE14 INDICATORS PASS 18/18'
   'Assemble13FX.py'='PHASE13 FX PASS'
   'Assemble13UI.py'='PHASE13 UI PASS'
   'Test13FeelAndVFX.py'='PHASE13 FEEL PASS 4/4'
   'Test12Polish.py'='PHASE12 POLISH PASS 5/5'
   'Test11Overhaul.py'='PHASE11 OVERHAUL PASS 7/7'
  }[[IO.Path]::GetFileName($scriptPath)]
  if ($expected -and !(Select-String -LiteralPath $log -SimpleMatch $expected -Quiet)) {throw "Missing $expected in $log"}
  if (Select-String -LiteralPath $log -Pattern 'Failed to compile Material|: Error:|MOBA3 CHECK FAIL|Ensure condition failed|Blueprint Runtime Error' -Quiet) {throw "Phase 13 gate failed. See $log"}
 }
 if ($Phase -in @('12','13','14','15','16','17','18','19','20') -and ($Phase -eq '12' -or $scriptPath.EndsWith('/Test12Polish.py'))) {
  $markers=@{
   'Assemble12Anim.py'='PHASE12 ANIM PASS 3/3'
   'Assemble12Camera.py'='PHASE12 CAMERA PASS'
   'Assemble12Indicators.py'='PHASE14 INDICATORS PASS 18/18'
   'Assemble12UI.py'='PHASE12 UI PASS'
   'build_mojia_1v1_map.py'='PHASE11 MAP PASS 6/6'
   'Test12Polish.py'='PHASE12 POLISH PASS 5/5'
   'Test11Overhaul.py'='PHASE11 OVERHAUL PASS 7/7'
  }
  $log="$out\$Action.log"
  $expected=$markers[[IO.Path]::GetFileName($scriptPath)]
  if ($expected -and !(Select-String -LiteralPath $log -SimpleMatch $expected -Quiet)) {throw "Missing $expected in $log"}
  if (Select-String -LiteralPath $log -Pattern 'Failed to compile Material|: Error:|MOBA3 CHECK FAIL|Ensure condition failed|Blueprint Runtime Error' -Quiet) {throw "Phase 12 gate failed. See $log"}
  if ($scriptPath.EndsWith('/Test12Polish.py')) {
   foreach ($hit in @('LiuEr_Leap','LiuEr_Pillar','LiuEr_Cleave','LiuEr_Advance','Hainuo_Traverse','Milady_Launch')) {
    if (!(Select-String -LiteralPath $log -SimpleMatch "Authoritative montage contact AM12_$hit" -Quiet)) {throw "Missing contact $hit"}
   }
  }
 }
 if ($Phase -eq '11') {
  $markers=@{
   'build_mojia_1v1_map.py'='PHASE11 MAP PASS 6/6'
   'Assemble11Arch.py'='PHASE11 ARCH PASS 12/12'
   'Assemble11UI.py'='PHASE11 UI PASS'
   'Assemble11FX.py'='PHASE11 FX PASS'
   'Test11Overhaul.py'='PHASE11 OVERHAUL PASS 7/7'
  }
  $expected=$markers[[IO.Path]::GetFileName($scriptPath)]
  $log="$out\$Action.log"
  if ($expected -and !(Select-String -LiteralPath $log -SimpleMatch $expected -Quiet)) {throw "Missing $expected in $log"}
  if (Select-String -LiteralPath $log -Pattern 'Failed to compile Material /Game/Blueprints/|: Error:|MOBA3 CHECK FAIL|Ensure condition failed' -Quiet) {throw "Phase 11 gate failed. See $log"}
 }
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
