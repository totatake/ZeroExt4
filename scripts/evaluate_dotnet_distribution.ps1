param(
    [string]$EvalRoot = "$PSScriptRoot\..\build\eval-dotnet"
)

$ErrorActionPreference = "Stop"
$RepoRoot = (Resolve-Path "$PSScriptRoot\..").Path
$GuiProj = Join-Path $RepoRoot "gui\ZeroExt4.Gui\ZeroExt4.Gui.csproj"
$NugetConfig = Join-Path $RepoRoot "gui\nuget.config"
$CoreExe = Join-Path $RepoRoot "build\zeroext4.exe"
$PkgScript = Join-Path $RepoRoot "scripts\package_release.ps1"

if (-not (Test-Path $CoreExe)) {
    throw "build\zeroext4.exe not found; run build_and_test.ps1 -SkipGui first."
}

$EnvBase = Join-Path $RepoRoot "build\dotnet-env"
$UserNugetCfg = Join-Path $env:APPDATA "NuGet\NuGet.Config"
try {
    if (Test-Path $UserNugetCfg) { [void][System.IO.File]::OpenRead($UserNugetCfg).Dispose() }
} catch {
    New-Item -ItemType Directory -Force -Path $EnvBase | Out-Null
    $env:APPDATA = $EnvBase
    $env:LOCALAPPDATA = $EnvBase
    $env:DOTNET_CLI_HOME = $EnvBase
}
$env:DOTNET_SKIP_FIRST_TIME_EXPERIENCE = "1"
$env:DOTNET_CLI_TELEMETRY_OPTOUT = "1"

if (Test-Path $EvalRoot) { Remove-Item -Recurse -Force $EvalRoot }
New-Item -ItemType Directory -Force -Path $EvalRoot | Out-Null

function Measure-GuiWindowStartupMs {
    param([string]$ExePath)
    $sw = [System.Diagnostics.Stopwatch]::StartNew()
    $p = Start-Process -FilePath $ExePath -PassThru
    try {
        while (-not $p.HasExited -and $sw.ElapsedMilliseconds -lt 30000) {
            $p.Refresh()
            if ($p.MainWindowHandle -ne [IntPtr]::Zero) {
                $sw.Stop()
                return [int]$sw.ElapsedMilliseconds
            }
            Start-Sleep -Milliseconds 15
        }
        return -1
    } finally {
        if (-not $p.HasExited) {
            try { [void]$p.CloseMainWindow() } catch {}
            if (-not $p.WaitForExit(1500)) {
                try { $p.Kill() } catch {}
                $p.WaitForExit(1000) | Out-Null
            }
        }
    }
}

$Configs = @(
    @{ Name = "FD";     SelfContained = "false"; R2R = "false"; UseRid = $false },
    @{ Name = "FD-R2R"; SelfContained = "false"; R2R = "true";  UseRid = $true  },
    @{ Name = "SC";     SelfContained = "true";  R2R = "false"; UseRid = $true  },
    @{ Name = "SC-R2R"; SelfContained = "true";  R2R = "true";  UseRid = $true  }
)

$Results = @()
foreach ($cfg in $Configs) {
    $outDir = Join-Path $EvalRoot $cfg.Name
    $zipDir = Join-Path $EvalRoot ("zip-" + $cfg.Name)
    New-Item -ItemType Directory -Force -Path $outDir, $zipDir | Out-Null

    $pubArgs = @(
        "publish", $GuiProj, "-c", "Release",
        "--configfile", $NugetConfig,
        "-p:DebugType=none",
        "-p:RestoreSources=https://api.nuget.org/v3/index.json",
        "-o", $outDir, "-m:1"
    )
    if ($cfg.UseRid) {
        $pubArgs += @("-r", "win-x64", "-p:SelfContained=$($cfg.SelfContained)", "-p:PublishReadyToRun=$($cfg.R2R)")
    } else {
        $pubArgs += @("-p:SelfContained=false", "-p:PublishReadyToRun=false")
    }

    & dotnet @pubArgs | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "dotnet publish failed for $($cfg.Name)" }
    Copy-Item -Path $CoreExe -Destination (Join-Path $outDir "zeroext4.exe") -Force

    # Measure uncompressed artifacts (excluding *.pdb)
    $files = Get-ChildItem -Path $outDir -Recurse -File | Where-Object { $_.Extension -ine ".pdb" }
    $totalBytes = ($files | Measure-Object -Property Length -Sum).Sum

    # Deterministic ZIP via package_release.ps1
    & $PkgScript -Version "0.0.0-eval" -GuiDir $outDir -OutDir $zipDir -FlavorSuffix "-$($cfg.Name)" | Out-Null
    $zipFile = Get-ChildItem -Path $zipDir -Filter "*.zip" | Select-Object -First 1
    $zipBytes = $zipFile.Length

    # --self-test
    $guiExe = Join-Path $outDir "ZeroExt4Gui.exe"
    $stSw = [System.Diagnostics.Stopwatch]::StartNew()
    $stProc = Start-Process -FilePath $guiExe -ArgumentList "--self-test" -NoNewWindow -Wait -PassThru
    $stSw.Stop()

    # zeroext4 doctor WinFsp check beside GUI
    $docRaw = & (Join-Path $outDir "zeroext4.exe") doctor --json | Out-String
    $docObj = $docRaw | ConvertFrom-Json
    $winfspOk = [bool]$docObj.winfsp.available

    # Real GUI window startup: 1st (cold-ish) + 3 warm runs
    $coldMs = Measure-GuiWindowStartupMs -ExePath $guiExe
    $warmRuns = @()
    for ($k = 0; $k -lt 3; $k++) {
        $warmRuns += (Measure-GuiWindowStartupMs -ExePath $guiExe)
    }
    $warmSorted = $warmRuns | Sort-Object
    $warmMedian = $warmSorted[1]

    $Results += [PSCustomObject]@{
        Config      = $cfg.Name
        Files       = $files.Count
        RawBytes    = [long]$totalBytes
        RawMiB      = [math]::Round($totalBytes / 1MB, 2)
        ZipBytes    = [long]$zipBytes
        ZipMiB      = [math]::Round($zipBytes / 1MB, 2)
        SelfTestMs  = [int]$stSw.ElapsedMilliseconds
        SelfTestOk  = ($stProc.ExitCode -eq 0)
        WinFspOk    = $winfspOk
        WindowColdMs = $coldMs
        WindowWarmMs = $warmMedian
    }
}

$cpu = (Get-CimInstance Win32_Processor | Select-Object -First 1).Name
$os = (Get-CimInstance Win32_OperatingSystem).Caption
$sdkVer = (& dotnet --version).Trim()
Write-Host ""
Write-Host "Machine: $cpu | $os | .NET SDK $sdkVer"
$Results | Format-Table -AutoSize
