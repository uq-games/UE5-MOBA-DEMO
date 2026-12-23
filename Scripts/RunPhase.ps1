param(
    [string]$Phase = '3B',
    [string]$Action = 'Build',
    [string]$Script = '',
    [string]$Engine = 'G:\Program Files\Epic Games\UE_5.9\Engine'
)
$ErrorActionPreference = 'Stop'

function Get-MobaEditorOptions([string]$Name, [string]$Batch) {
    $verbose = $Name -in @(
        'Test11Overhaul.py', 'Test12Polish.py', 'Test13FeelAndVFX.py', 'Test14ComboAINexus.py',
        'Test15AudioAndCloth.py', 'Test16LiuErAnim.py', 'Test17AIBTPatienceCollision.py', 'TestLiuErHitDecals.py'
    ) -or $Name -match '^Test(18|19|20).*\.py$'
    $fullHD = $verbose -or $Name -in @('TestMobaUI.py', 'Test8VFX.py', 'Test9.py', 'Test10Marks.py')

    if ($Name -in @('Test15AudioAndCloth.py', 'Test20Metrics.py')) { '-AudioMixer' } else { '-nosound' }
    if ($fullHD) { '-ResX=1920 -ResY=1080' } else { '-ResX=1280 -ResY=720' }
    if ($verbose) { '-LogCmds="LogTemp Verbose"' }
    if ($Name -eq 'TestEditorStartup.py') { '-language=zh-CN -locale=zh-CN -LogCmds="LogAutomationTest Log"' }
    if ($Batch -eq '10' -and $Name -in @('AssembleCombatFX.py', 'Assemble10Final.py')) { '-MobaDomainOnly' }
}

function Get-MobaPhaseMarkers([string]$Name, [string]$Batch, [string]$Run) {
    # A regression uses the same checks even when rerun in another phase's output directory.
    $tests = @{
        'Check20Architecture.py' = 'PHASE20 ARCHITECTURE BINDINGS PASS'
        'Check20CookRoots.py' = 'PHASE20 COOK ROOTS PASS'
        'TestKeyboard.py' = 'LogPython: KEYBOARD PASS'
        'TestMobaUI.py' = 'MOBA UI LAYOUT PASS 10/10'
        'Test8VFX.py' = 'PHASE8 GALLERY PASS 16/16'
        'Test9.py' = 'PHASE9 SHOWCASE PASS 12/12'
        'Test10Marks.py' = 'PHASE10 MARKS PASS 5/5'
        'Test10Core.py' = 'PHASE10 CORE PASS 7/7'
        'Test11Overhaul.py' = 'PHASE11 OVERHAUL PASS 7/7'
        'Test12Polish.py' = 'PHASE12 POLISH PASS 5/5'
        'Test13FeelAndVFX.py' = 'PHASE13 FEEL PASS 4/4'
        'Test14ComboAINexus.py' = 'PHASE14 COMBAT PASS 3/3'
        'Test15AudioAndCloth.py' = 'PHASE15 PIE PASS 3/3'
        'Test16LiuErAnim.py' = 'PHASE16 ANIM PASS 7/7'
        'Test17AIBTPatienceCollision.py' = 'PHASE17 PIE PASS 3/3'
        'Test18CraftRecoveryBotBT.py' = 'PHASE18 PIE PASS 6/6'
        'Test19VisualOverhaul.py' = 'PHASE19 VISUAL PASS 24/24'
        'Test19WeaponLife.py' = 'PHASE19 WEAPON LIFETIME PASS'
        'Test20ChainStress.py' = 'PHASE20 STRESS PASS 6/6'
        'Test20CueLife.py' = 'PHASE20 GUIDE PASS 3/3'
        'Test20DelayedAck.py' = 'PHASE20 DELAY PASS 3/3'
        'Test20LaneHandoff.py' = 'PHASE20 LANE PASS 6/6'
        'Test20Metrics.py' = 'PHASE20 METRICS PASS'
        'Test20MovementRecovery.py' = 'PHASE20 MOVEMENT RECOVERY PASS 1/1'
        'Test20WeakNet.py' = 'PHASE20 WEAK PASS'
        'Test20WidgetLifecycle.py' = 'PHASE20 WIDGET LIFECYCLE PASS'
        'TestLiuErHitDecals.py' = 'HIT DECALS PASS'
    }
    if ($tests.ContainsKey($Name)) { $tests[$Name] }
    if ($Name -eq 'Test12Polish.py') {
        foreach ($hit in 'LiuEr_Leap','LiuEr_Pillar','LiuEr_Cleave','LiuEr_Advance','Hainuo_Traverse','Milady_Launch') {
            "Authoritative montage contact AM12_$hit"
        }
    }
    if ($Name -eq 'TestEditorStartup.py') {
        'LogAutomationTest: FUnifiedErrorTest_CreateErrorMessage:'
        'LogAutomationTest: FUnifiedErrorTest_CreateErrorMessageWithContext:'
        'LogAutomationTest: FStructuredLogFormatTest:'
        'LogPython: EDITOR STARTUP PASS'
    }

    # The same authoring script can have different contracts in historical releases.
    $assets = @{
        'AlignMobaUI.py' = 'MOBA TYPOGRAPHY PASS 3/3'
        'Assemble10Final.py' = 'PHASE10 ASSEMBLY PASS'
    }
    if ($Batch -in @('14','15','16','16Staff','17','Hit','18','19','20')) {
        $assets += @{
            'Assemble12Anim.py' = 'PHASE16 FIT PASS 7/7'
            'Assemble12Indicators.py' = 'PHASE14 INDICATORS PASS 18/18'
            'Assemble14Combo.py' = 'PHASE14 COMBO PASS'
            'Assemble14Defense.py' = 'PHASE14 DEFENSE PASS Red'
            'Assemble15Audio.py' = 'PHASE15 AUDIO BINDINGS PASS'
            'Assemble17AIAndUI.py' = $(if ($Run -eq 'Readback17') {'PHASE17 READBACK PASS'} else {'PHASE17 ASSEMBLY PASS'})
            'Assemble18WrapUp.py' = $(if ($Run -eq 'Readback18') {'PHASE18 READBACK PASS'} else {'PHASE18 ASSEMBLY PASS'})
            'Assemble19Impact.py' = 'PHASE19 IMPACT PASS 3/3'
            'Assemble19Slash.py' = 'PHASE19 SLASH PASS 12/12'
            'Assemble19Weapons.py' = 'PHASE19 ARMS PASS 3/3'
            'Bind20HeroUI.py' = $(if ($Run -eq 'BindHeroUI') {'PHASE20 HERO UI BIND PASS 3'} else {'PHASE20 HERO UI READBACK PASS 3'})
            'BuildGoldenStaff.py' = 'STAFF ASSEMBLY PASS'
            'Inspect16WukongAnims.py' = 'PHASE16 PROFILE PASS'
            'Inspect19Rigs.py' = 'PHASE19 PROFILE PASS'
            'build_mojia_1v1_map.py' = 'PHASE14 NAV PASS 46/46'
        }
    } elseif ($Batch -in @('12','13')) {
        $assets['Assemble12Anim.py'] = 'PHASE12 ANIM PASS 3/3'
        $assets['Assemble12Indicators.py'] = 'PHASE14 INDICATORS PASS 18/18'
        if ($Batch -eq '13') {
            $assets['Assemble13Spear.py'] = 'PHASE13 SPEAR PASS 2/2'
            $assets['Assemble13FX.py'] = 'PHASE13 FX PASS'
            $assets['Assemble13UI.py'] = 'PHASE13 UI PASS'
        } else {
            $assets['Assemble12Camera.py'] = 'PHASE12 CAMERA PASS'
            $assets['Assemble12UI.py'] = 'PHASE12 UI PASS'
            $assets['build_mojia_1v1_map.py'] = 'PHASE11 MAP PASS 6/6'
        }
    } elseif ($Batch -eq '11') {
        $assets += @{
            'build_mojia_1v1_map.py' = 'PHASE11 MAP PASS 6/6'
            'Assemble11Arch.py' = 'PHASE11 ARCH PASS 12/12'
            'Assemble11UI.py' = 'PHASE11 UI PASS'
            'Assemble11FX.py' = 'PHASE11 FX PASS'
        }
    }
    if ($assets.ContainsKey($Name)) { $assets[$Name] }
}

function Assert-MobaPhaseLog([string]$Name, [string]$Batch, [string]$Run, [string]$Log) {
    $markers = @(Get-MobaPhaseMarkers $Name $Batch $Run)
    foreach ($marker in $markers) {
        if (!(Select-String -LiteralPath $Log -SimpleMatch $marker -Quiet)) {
            throw "Missing $marker in $Log"
        }
    }
    # Startup smoke tests can log an error without failing the editor process.
    $failure = 'LogAutomationTest: Error:|Fatal error:'
    if ($Batch -in @('12','13','14','15','16','16Staff','17','Hit','18','19','20') -or
        $Name -match '^Test(18|19|20)' -or ($Name -match '^(Test|Check20)' -and $markers.Count) -or $Name -eq 'AlignMobaUI.py') {
        $failure += '|Failed to compile Material|: Error:|MOBA3 CHECK FAIL|Ensure condition failed|Blueprint Runtime Error'
    } elseif ($Batch -eq '11' -or $Name -like 'Assemble10*.py') {
        $failure += '|Failed to compile Material /Game/Blueprints/|: Error:'
        if ($Batch -eq '11') { $failure += '|MOBA3 CHECK FAIL|Ensure condition failed' }
    }
    if (Select-String -LiteralPath $Log -Pattern $failure -Quiet) { throw "Phase $Batch failed. See $Log" }
}

function Invoke-MobaEvidenceGate([string]$Name, [string]$Log) {
    $checks = @{
        'Test20Metrics.py' = @('MetricGate20.py')
        'Test20ChainStress.py' = @('StressGate20.py')
        'Test20MovementRecovery.py' = @('WeakGate20.py','--saturation')
        'Test20DelayedAck.py' = @('WeakGate20.py','--delay')
        'Test20LaneHandoff.py' = @('LaneGate20.py')
        'Test20WeakNet.py' = @('WeakGate20.py')
        'TestLiuErHitDecals.py' = @('VerifyHitDecals.py')
        'Test15AudioAndCloth.py' = @('Verify15Voices.py')
    }
    if (!$checks.ContainsKey($Name)) { return }
    $gate = $checks[$Name][0]
    $options = @($checks[$Name] | Select-Object -Skip 1)
    & python -B "$PSScriptRoot/$gate" $Log @options
    if ($LASTEXITCODE) { throw "$gate rejected the evidence in $Log" }
}

Push-Location -LiteralPath "$PSScriptRoot/.."
try {
    $root = (Get-Location).Path
    $enginePath = (Resolve-Path -LiteralPath $Engine).Path
    $out = "$root\Saved\Phase$($Phase)_Verification"
    New-Item -ItemType Directory -Force -Path $out | Out-Null
    $project = "$root\MobaDemo.uproject"
    if ($Action -eq 'Build') {
        if (Get-CimInstance Win32_Process -Filter "Name='UnrealEditor.exe'" | Where-Object {$_.CommandLine -match 'MobaDemo\.uproject'}) {
            throw 'Close MobaDemo editor before build'
        }
        & "$enginePath\Build\BatchFiles\Build.bat" MobaDemoEditor Win64 Development "-Project=$project" -WaitMutex -NoHotReloadFromIDE 2>&1 | Tee-Object "$out\EditorBuild.log"
        if ($LASTEXITCODE -or (Select-String -LiteralPath "$out\EditorBuild.log" -Pattern 'C4996|deprecated|\u5f03\u7528|\berror( [A-Z]+\d+)?:' -Quiet)) {
            throw 'Build gate failed'
        }
        return
    }

    $scriptPath = (Resolve-Path -LiteralPath $Script).Path.Replace('\','/')
    $name = [IO.Path]::GetFileName($scriptPath)
    $log = "$out\$Action.log"
    $previous = if (Test-Path -LiteralPath $log) { (Get-Item -LiteralPath $log).LastWriteTimeUtc }
    $argsUE = @(
        ('"' + $project + '"')
        '/Game/Assets/Maps/L_Mojia1v1'
        ('-ExecutePythonScript="' + $scriptPath + '"')
        '-unattended -NoSplash -NoP4 -NoLiveCoding -RenderOffscreen -ModelContextProtocolPort=18766'
        ('-abslog="' + $log + '"')
        Get-MobaEditorOptions $name $Phase
    )
    $editor = Start-Process "$enginePath\Binaries\Win64\UnrealEditor.exe" -ArgumentList $argsUE -WindowStyle Hidden -PassThru
    # Wait for this editor alone. Trace services may be shared across projects.
    $editor.WaitForExit()
    if ($editor.ExitCode) { throw "Editor failed $($editor.ExitCode). See $log" }
    if ((Get-Item -LiteralPath $log).LastWriteTimeUtc -eq $previous) { throw "No fresh log for $name at $log" }
    Assert-MobaPhaseLog $name $Phase $Action $log
    Invoke-MobaEvidenceGate $name $log
} finally {
    Pop-Location
}
