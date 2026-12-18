# Editor verification by default. All also runs packaging, process checks and the historical suites.
[CmdletBinding()]
param(
    [ValidateSet('Editor','All','Build','Package','Play','Report')]
    [string]$Stage='Editor',
    [string]$From='',
    [string]$Engine='G:\Program Files\Epic Games\UE_5.9\Engine'
)
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot/..").Path
$out=Join-Path $root 'Saved/Phase20_Verification'
$cases=[ordered]@{
    Startup            = 'TestEditorStartup.py'
    Bindings           = 'Check20Architecture.py'
    ReadbackHeroUI     = 'Bind20HeroUI.py'
    Readback18         = 'Assemble18WrapUp.py'
    ReadbackWeapons    = 'Assemble19Weapons.py'
    ReadbackSlash      = 'Assemble19Slash.py'
    ReadbackImpact     = 'Assemble19Impact.py'
    Weak               = 'Test20WeakNet.py'
    Delayed            = 'Test20DelayedAck.py'
    Saturation         = 'Test20MovementRecovery.py'
    Stress             = 'Test20ChainStress.py'
    Guide              = 'Test20CueLife.py'
    Lane               = 'Test20LaneHandoff.py'
    Metrics            = 'Test20Metrics.py'
    Lifetime           = 'Test19WeaponLife.py'
    Contact            = 'TestLiuErHitDecals.py'
    Visual             = 'Test19VisualOverhaul.py'
    Layout             = 'TestMobaUI.py'
    Craft              = 'Test18CraftRecoveryBotBT.py'
    AI                 = 'Test17AIBTPatienceCollision.py'
    Action             = 'Test16LiuErAnim.py'
    Audio              = 'Test15AudioAndCloth.py'
    Combat             = 'Test14ComboAINexus.py'
    Feel               = 'Test13FeelAndVFX.py'
    Polish             = 'Test12Polish.py'
    Overhaul           = 'Test11Overhaul.py'
    Core               = 'Test10Core.py'
    Keyboard           = 'TestKeyboard.py'
}
if ($Stage -eq 'Editor') {
    # Read UE's Asset Registry for inventory only. No BuildCookRun, stand-alone smoke or stress loop.
    $selected=[ordered]@{CookRoots='Check20CookRoots.py'}
    foreach ($key in 'Startup','Bindings','ReadbackHeroUI','Visual','Weak','Craft','Keyboard','Metrics') {
        $selected[$key]=$cases[$key]
    }
    $cases=$selected
}
if ($From -and ($Stage -ne 'Play' -or !$cases.Contains($From))) {
    throw "Use -Stage Play -From <action>. Available actions: $($cases.Keys -join ', ')"
}
if ($Stage -ne 'Report') {
    $Engine=(Resolve-Path -LiteralPath $Engine).Path
    foreach ($path in 'Binaries\Win64\UnrealEditor.exe','Build\BatchFiles\Build.bat') {
        if (!(Test-Path -LiteralPath (Join-Path $Engine $path) -PathType Leaf)) {
            throw "Missing $path at $Engine. Pass the path of the UE 5.9 Engine directory with -Engine."
        }
    }
}

function Invoke-MobaReleasePhase {
    param([string]$Action)
    $options=@('20',$Action)
    if ($Action -ne 'Build') {$options+=Join-Path $PSScriptRoot $cases[$Action]}
    Write-Host "START $Action $([DateTime]::UtcNow.ToString('o'))"
    & powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$PSScriptRoot/RunPhase.ps1" @options -Engine $Engine
    if ($LASTEXITCODE) {throw "Failed $Action. See $out"}
    Write-Host "PASS $Action $([DateTime]::UtcNow.ToString('o'))"
}

function Invoke-MobaReleaseCheck {
    param([string]$Log, [string[]]$Options)
    & python -X utf8 @Options | Tee-Object -FilePath (Join-Path $out "$Log.log")
    if ($LASTEXITCODE) {throw "Failed $Log. See $out"}
}

Push-Location $root
try {
    New-Item -ItemType Directory -Force -Path $out | Out-Null
    if ($Stage -in 'All','Editor','Build') {
        Invoke-MobaReleasePhase Build
        Invoke-MobaReleaseCheck Audit @('Scripts/AuditPhase.py','9')
        if (!(Select-String -LiteralPath "$out/Audit.log" -SimpleMatch 'Violations = 0' -Quiet)) {
            throw 'Missing architecture rule result'
        }
    }
    if ($Stage -in 'All','Package') {
        & "$PSScriptRoot/Package20.ps1" -Kind Both -Engine $Engine
        & "$PSScriptRoot/Smoke20.ps1" -Suite All -Engine $Engine
    }
    if ($Stage -in 'All','Editor','Play') {
        $active=!$From
        foreach ($action in $cases.Keys) {
            if ($action -eq $From) {$active=$true}
            if (!$active) {continue}
            Invoke-MobaReleasePhase $action
            if ($action -eq 'ReadbackHeroUI') {
                Invoke-MobaReleaseCheck ArchitectureAudit @('Scripts/Audit20Architecture.py','--controls','--bindings')
            }
        }
    }
    if ($Stage -eq 'Editor') {
        & python -X utf8 Scripts/Report20.py --editor
        if ($LASTEXITCODE) {throw 'Editor evidence did not validate'}
        Write-Host "Editor review: $out/index.html"
    }
    if ($Stage -in 'All','Report') {
        Invoke-MobaReleaseCheck Waves @('Scripts/Test15Waves.py','--phase20')
        Invoke-MobaReleaseCheck NegativeControls @('Scripts/Test20Proofs.py')
        & python -X utf8 Scripts/Report20.py
        if ($LASTEXITCODE) {throw 'Release evidence did not validate'}
        Write-Host "Report: $out/index.html"
    }
} finally {
    Pop-Location
}
