param(
    [ValidateRange(1, 1800)]
    [int] $TimeoutSeconds = 300
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$editor = Join-Path (Split-Path -Parent $root) 'UE_5.5\Engine\Binaries\Win64\UnrealEditor.exe'
$project = Join-Path $root 'DarkerRun.uproject'
$map = '/Game/DepthsBelow/Maps/Map_Main'
$mapUrl = "$map`?game=/Script/VillagePlayer.VillageGameMode"
$logPath = Join-Path $root 'Saved\Logs\DarkerRun.log'
$output = Join-Path $root 'QA\M0'
$names = @('01_fp_idle.png', '02_fp_action.png', '03_tp_view.png')
$desktop = $env:DARKERRUN_QA_DESKTOP
$mutex = New-Object System.Threading.Mutex($false, 'Local\DarkerRun-M0-QA')
try {
    try { $locked = $mutex.WaitOne(0) }
    catch [System.Threading.AbandonedMutexException] { $locked = $true }
    if (-not $locked) { throw 'Another M0 QA run is using the report and log.' }

    $runId = '.run-' + [guid]::NewGuid().ToString('N')
    $staging = Join-Path $output $runId
    New-Item -ItemType Directory -Path $staging -Force | Out-Null
    New-Item -ItemType Directory -Path (Split-Path -Parent $logPath) -Force | Out-Null
    $report = [ordered]@{
        passed = $false
        startedUtc = [datetime]::UtcNow.ToString('o')
        desktop = $desktop
        isolatedDesktopVerified = $false
        processId = $null
        exitCode = $null
        forcedStop = $false
        processExited = $false
        map = $map
        log = 'Saved/Logs/DarkerRun.log'
        currentRunLog = $false
        runId = $runId
        screenshots = @()
        errors = @()
    }

    $game = $null
    try {
        if (-not $desktop -or -not $env:DARKERRUN_QA_PYTHONW) {
            throw 'Run this script via Scripts/run_qa_background.py.'
        }
        $probe = Join-Path $PSScriptRoot 'run_qa_background.py'
        $proof = Start-Process -FilePath $env:DARKERRUN_QA_PYTHONW `
            -ArgumentList ('"{0}" --check-desktop {1}' -f $probe, $desktop) `
            -WindowStyle Hidden -PassThru -Wait
        $report.isolatedDesktopVerified = $proof.ExitCode -eq 0
        $proof.Dispose()
        if (-not $report.isolatedDesktopVerified) { throw 'The GUI child did not inherit the QA desktop.' }

        # RenderOffscreen keeps D3D12 rendering without depending on an active desktop swap chain.
        $gameArgs = @(
            ('"{0}"' -f $project), ('"{0}"' -f $mapUrl), '-game', '-windowed',
            '-ResX=1920', '-ResY=1080', '-NoSplash', '-ExecCmds=DisableAllScreenMessages',
            '-ForceRes', '-RenderOffscreen', '-Unattended', '-NoCrashDialog',
            ('-abslog="{0}"' -f $logPath), ('-SwordReel="{0}"' -f $staging),
            '-SwingAudit=m0', '-AuditNoImages', '-DarkerTransientSave'
        )
        $report.arguments = $gameArgs
        $game = Start-Process -FilePath $editor -ArgumentList $gameArgs -WorkingDirectory $root `
            -WindowStyle Hidden -PassThru
        $report.processId = $game.Id
        if (-not $game.WaitForExit($TimeoutSeconds * 1000)) {
            throw "DarkerRun did not exit within $TimeoutSeconds seconds."
        }
    } catch {
        $report.errors += $_.Exception.Message
    } finally {
        if ($null -ne $game) {
            if (-not $game.HasExited) {
                $report.forcedStop = $true
                try { $game.Kill() }
                catch { if (-not $game.HasExited) { $report.errors += $_.Exception.Message } }
            }
            $report.processExited = $game.WaitForExit(15000)
            if ($report.processExited) { $report.exitCode = $game.ExitCode }
            $game.Dispose()
        }
    }
    if (-not $report.processExited -or $report.exitCode -ne 0 -or $report.forcedStop) {
        $report.errors += 'UnrealEditor did not exit normally.'
    }

    $log = ''
    if (Test-Path -LiteralPath $logPath -PathType Leaf) {
        $candidate = [string](Get-Content -Raw -Encoding UTF8 -LiteralPath $logPath)
        $report.currentRunLog = $candidate.Contains($runId)
        if ($report.currentRunLog) { $log = $candidate }
    }
    if (-not $report.currentRunLog) { $report.errors += 'The log does not identify this QA run.' }
    $report.requiredLogMarkers = [ordered]@{
        player = $log.Contains('Dark 10817 player')
        duel = $log.Contains('Dungeon duel ready')
        mapLoaded = $log -match ('LogLoad: LoadMap: ' + [regex]::Escape($map) + '\?')
        fpIdle = $log.Contains('M0 QA capture: fp_idle')
        fpGuard = $log.Contains('M0 QA capture: fp_guard')
        tpAfterV = $log.Contains('M0 QA capture: tp_after_v')
    }
    foreach ($marker in $report.requiredLogMarkers.Keys) {
        if (-not $report.requiredLogMarkers[$marker]) { $report.errors += "Missing log marker: $marker" }
    }
    $report.prohibitedLogCounts = [ordered]@{}
    foreach ($phrase in @('Fatal error', 'ensure condition', 'Dark motion asset or skeleton mismatch')) {
        $count = [regex]::Matches($log, [regex]::Escape($phrase), 'IgnoreCase').Count
        $report.prohibitedLogCounts[$phrase] = $count
        if ($count) { $report.errors += "Found $count log matches for $phrase" }
    }
    $report.logWarnings = @($log -split '\r?\n' | Where-Object { $_ -match 'Log\w+: Warning:' })
    $report.logErrors = @($log -split '\r?\n' | Where-Object { $_ -match 'Log\w+: Error:' })
    $selected = [regex]::Match($log, 'LogD3D12RHI: Chosen D3D12 Adapter Id = (\d+)')
    $adapter = [regex]::Match($log, ('LogD3D12RHI: Found D3D12 adapter ' +
        $selected.Groups[1].Value + ': ([^\r\n]+?) \(VendorId: ([0-9a-fA-F]+),'))
    $report.gpu = $adapter.Groups[1].Value
    $report.gpuVendorId = $adapter.Groups[2].Value
    if (-not $selected.Success -or $report.gpuVendorId -notin @('10de', '1002', '8086')) {
        $report.errors += 'The log does not identify a selected D3D12 hardware GPU.'
    }

    Add-Type -AssemblyName System.Drawing
    foreach ($name in $names) {
        $path = Join-Path $staging $name
        try {
            $file = Get-Item -LiteralPath $path
            $bitmap = [System.Drawing.Bitmap]::new($file.FullName)
            try {
                $preview = $bitmap.GetThumbnailImage(96, 54, $null, [IntPtr]::Zero)
                try {
                    $luma = [System.Collections.Generic.List[int]]::new()
                    for ($y = 0; $y -lt $preview.Height; $y++) {
                        for ($x = 0; $x -lt $preview.Width; $x++) {
                            $rgb = ([System.Drawing.Bitmap] $preview).GetPixel($x, $y)
                            $luma.Add([int](0.213 * $rgb.R + 0.715 * $rgb.G + 0.072 * $rgb.B))
                        }
                    }
                    $luma.Sort()
                    $p05 = $luma[[int]($luma.Count * 0.05)]
                    $p95 = $luma[[int]($luma.Count * 0.95)]
                } finally { $preview.Dispose() }
                $capture = [ordered]@{
                    file = $name
                    width = $bitmap.Width
                    height = $bitmap.Height
                    bytes = $file.Length
                    lumaP05 = $p05
                    lumaP95 = $p95
                    sha256 = (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash
                }
                $report.screenshots += $capture
                if ($bitmap.RawFormat.Guid -ne [System.Drawing.Imaging.ImageFormat]::Png.Guid -or
                    $capture.width -ne 1920 -or $capture.height -ne 1080 -or ($p95 - $p05) -lt 15) {
                    $report.errors += "Unexpected size, format, or low contrast: $name"
                }
            } finally { $bitmap.Dispose() }
        } catch { $report.errors += "${name}: $($_.Exception.Message)" }
    }
    if (@($report.screenshots | ForEach-Object { $_.sha256 } | Select-Object -Unique).Count -ne $names.Count) {
        $report.errors += 'Expected three distinct screenshots from this run.'
    }
    if (-not $report.errors.Count) {
        foreach ($name in $names) {
            Move-Item -LiteralPath (Join-Path $staging $name) -Destination (Join-Path $output $name) -Force
        }
        Remove-Item -LiteralPath $staging
        $report.passed = $true
    }
    $report.finishedUtc = [datetime]::UtcNow.ToString('o')
    $report | ConvertTo-Json -Depth 6 | Set-Content -Encoding UTF8 -LiteralPath (Join-Path $output 'report.json')
    if ($report.passed) { exit 0 }
    exit 1
} finally {
    if ($locked) { $mutex.ReleaseMutex() }
    $mutex.Dispose()
}
