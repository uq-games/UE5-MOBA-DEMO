# Stage only inside this project's ignored build area. Use Windows PowerShell or pwsh.
[CmdletBinding()]
param(
    [ValidateSet('Both','Server','Client')][string]$Kind='Both',
    [string]$Engine='G:\Program Files\Epic Games\UE_5.9\Engine'
)
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot/..").Path
$project=Join-Path $root 'MobaDemo.uproject'
$uat=Join-Path $Engine 'Build\BatchFiles\RunUAT.bat'
$ubt=Join-Path $Engine 'Build\BatchFiles\Build.bat'
if (!(Test-Path -LiteralPath $uat) -or !(Test-Path -LiteralPath $ubt)){throw "No UE 5.9 build tools at $Engine"}
$verify=(New-Item -ItemType Directory -Force (Join-Path $root 'Saved\Phase20_Verification')).FullName
$builds=(New-Item -ItemType Directory -Force (Join-Path $root 'Saved\Phase20_Builds')).FullName

function Invoke-MobaBuildTool {
    param([string]$Tool,[string[]]$Options,[string]$LogPath)
    $savedPreference=$ErrorActionPreference
    $oldEncoding=[Console]::OutputEncoding
    try {
        # Native stderr can carry ordinary progress. Save every line and check the process exit status separately.
        [Console]::OutputEncoding=[Text.UTF8Encoding]::new($false)
        $ErrorActionPreference='Continue'
        $PSNativeCommandUseErrorActionPreference=$false
        "[$([DateTime]::UtcNow.ToString('o'))] $Tool $($Options -join ' ')" | Out-File -FilePath $LogPath -Append -Encoding utf8
        & $Tool @Options 2>&1 | ForEach-Object {
            $line=$_.ToString()
            if ($line -match '^\*+ |BUILD (FAILED|SUCCESSFUL)|(?i)error C[0-9]+|^Result:|^ExitCode=|AutomationTool exiting'){
                Write-Host $line
            }
            $line
        } | Out-File -FilePath $LogPath -Append -Encoding utf8 -Width 32760
        return $LASTEXITCODE
    } finally {
        [Console]::OutputEncoding=$oldEncoding
        $ErrorActionPreference=$savedPreference
    }
}

function Invoke-MobaPackage {
    param([string]$Flavor)
    $dest=Join-Path $builds $Flavor
    $log=Join-Path $verify "Package$Flavor.log"
    $server=$Flavor -eq 'Server'
    $target=if($server){'MobaDemoServer'}else{'MobaDemo'}
    $started=Get-Date
    if ((Test-Path -LiteralPath $dest) -and ((Get-Item -LiteralPath $dest).Attributes -band [IO.FileAttributes]::ReparsePoint)){
        throw "Stage directory must not redirect elsewhere: $dest"
    }
    if (Test-Path -LiteralPath $log) {
        $old=Join-Path $root 'Saved\ReleaseWork\Phase20History'
        New-Item -ItemType Directory -Force $old | Out-Null
        Move-Item -LiteralPath $log -Destination (Join-Path $old "Package$Flavor-$($started.ToString('yyyyMMdd-HHmmssfff')).log")
    }
    Write-Host "Building $target Win64 Development. See $log"
    if ($server) {
        $code=Invoke-MobaBuildTool $ubt @($target,'Win64','Development',"-Project=$project",'-WaitMutex','-NoHotReloadFromIDE') $log
        if ($code -ne 0) {
            if (Select-String -LiteralPath $log -SimpleMatch 'Server targets are not currently supported from this engine distribution' -Quiet){
                "UNSUPPORTED_SERVER_TARGET UBT=$code. Run the Game flag check, packaged Listen/Client and editor dedicated host tests." | Out-File $log -Encoding utf8 -Append
                Write-Warning "Installed engine rejected TargetType.Server. No server target executable produced."
                return
            }
            throw "Server build failed ($code). See $log"
        }
    }
    $options=@("-ScriptsForProject=$project",'BuildCookRun',"-project=$project",'-noP4','-unattended','-utf8output',
        '-platform=Win64','-build','-cook','-stage','-package','-pak','-iostore','-compressed',
        '-map=/Game/Assets/Maps/L_Mojia1v1',"-stagingdirectory=$dest",'-nodebuginfo')
    if ($server) {
        $options+=@('-server','-noclient','-serverplatform=Win64','-serverconfig=Development')
    } else {
        $options+=@('-target=MobaDemo','-clientconfig=Development')
    }
    $exit=Invoke-MobaBuildTool $uat $options $log
    # UAT copies its -abslog into the engine-specific AutomationTool log folder before returning.
    $pathRow=Select-String -LiteralPath $log -Pattern '^Commandlet log file is (.+)$' | Select-Object -Last 1
    $ubtRow=Select-String -LiteralPath $log -Pattern '^Log file: (.+[\\/]AutomationTool[\\/]Logs[\\/].+)[\\/]UBA-.+\.txt' | Select-Object -First 1
    $cookLog=$null
    if ($pathRow) {
        $candidates=@(Get-Item -LiteralPath $pathRow.Matches[0].Groups[1].Value -ErrorAction SilentlyContinue)
        if ($ubtRow) {
            $candidates+=@(Get-ChildItem -LiteralPath $ubtRow.Matches[0].Groups[1].Value -Filter 'Cook*.txt' -File -ErrorAction SilentlyContinue)
        }
        $cookLog=$candidates | Where-Object {$_.LastWriteTime -ge $started -and
            (Select-String -LiteralPath $_.FullName -SimpleMatch 'MobaDemo.uproject' -Quiet) -and
            (Select-String -LiteralPath $_.FullName -Pattern 'LogCook: .*Cooked packages' -Quiet)} |
            Sort-Object LastWriteTime -Descending | Select-Object -First 1
        if ($cookLog) {Copy-Item -LiteralPath $cookLog.FullName -Destination (Join-Path $verify "Cook$Flavor.log") -Force}
    }
    if ($exit -ne 0 -or !(Select-String -Path $log -SimpleMatch 'BUILD SUCCESSFUL' -Quiet)){
        throw "UAT failed ($exit). See $log"
    }
    if (Select-String -LiteralPath $log -Pattern 'Ensure condition failed|Fatal error:|Failed to compile Material|: Error:|Failed to load .*?/Game/|Can.t find file .*?/Game/|C4996|\bdeprecated\b.*MobaDemo' -Quiet){
        throw "Compile or Cook gate failed. See $log"
    }
    if (!$cookLog -or !(Select-String -LiteralPath $cookLog.FullName -Pattern 'Success - 0 error\(s\)' -Quiet)){
        throw "Cook log did not confirm zero errors for $Flavor"
    }
    $receipt=Get-Content -Raw -LiteralPath (Join-Path $root "Binaries\Win64\$target.target")
    $meta=$receipt | ConvertFrom-Json
    $expectedType=if ($server){'Server'}else{'Game'}
    if ($meta.TargetName -ne $target -or $meta.TargetType -ne $expectedType -or $meta.Platform -ne 'Win64' -or
        $meta.Configuration -ne 'Development' -or $receipt -match 'MobaTools'){
        throw "Unexpected target receipt for $target"
    }
    $link=Join-Path $root "Intermediate\Build\Win64\$($meta.Architecture)\$target\Development\$target.exe.rsp"
    $objects=Get-Content -LiteralPath $link | Where-Object {$_ -match '\.obj"?$'}
    if ($objects -match 'MobaTools' -or !($objects -match '[/\\]MobaDemo[/\\][^/\\]+\.obj')) {
        throw "Unexpected game or editor object list in $link"
    }
    $meta | Select-Object TargetName,TargetType,Platform,Configuration,Architecture,BuildSettingsVersion,Version,Launch,
        @{Name='LinkSha256';Expression={(Get-FileHash -Algorithm SHA256 -LiteralPath $link).Hash}},
        @{Name='LinkedGameObjects';Expression={@($objects -match '[/\\]MobaDemo[/\\][^/\\]+\.obj').Count}},
        @{Name='LinkedEditorTools';Expression={@($objects -match 'MobaTools').Count}} |
        ConvertTo-Json -Depth 4 | Out-File (Join-Path $verify "Receipt$Flavor.json") -Encoding utf8
    $gameExe=Get-ChildItem -LiteralPath $dest -Filter "$target.exe" -Recurse -File |
        Where-Object {$_.DirectoryName -like '*\MobaDemo\Binaries\Win64'} | Select-Object -First 1
    if (!$gameExe -or !(Get-ChildItem -LiteralPath $dest -Filter '*.utoc' -File -Recurse)){
        throw "Missing staged executable or IoStore output under $dest"
    }
    $size=(Get-ChildItem -LiteralPath $dest -File -Recurse | Measure-Object Length -Sum).Sum
    "STAGE_VERIFIED flavor=$Flavor bytes=$size executable=$($gameExe.FullName)" | Out-File $log -Encoding utf8 -Append
    Write-Host "STAGE_VERIFIED $Flavor $size bytes. $($gameExe.FullName)"
}
Push-Location $root
try {
    if ($Kind -in 'Server','Both'){Invoke-MobaPackage Server}
    if ($Kind -in 'Client','Both'){
        Invoke-MobaPackage Client
        & "$PSScriptRoot/InspectPackage20.ps1" -Engine $Engine
    }
} finally {
    Pop-Location
}
