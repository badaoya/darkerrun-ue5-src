param(
    [ValidateRange(30, 1800)]
    [int] $TimeoutSeconds = 400,
    [switch] $CapturePreviewSources
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$editor = Join-Path (Split-Path -Parent $root) 'UE_5.5\Engine\Binaries\Win64\UnrealEditor.exe'
$project = Join-Path $root 'DarkerRun.uproject'
$output = Join-Path $root 'QA\M1'
$desktop = $env:DARKERRUN_QA_DESKTOP
$names = @('01_hideout_lv1.png', '02_hideout_lv2.png', '03_hideout_lv3.png',
           '04_expedition_board.png', '05_dungeon_umg.png', '06_village_expedition.png')
$inspection = @('stash_panel.png', 'room_right.png', 'room_rear.png', 'room_left.png')
$maps = @('/Game/Hideout/Maps/Hideout', '/Game/DepthsBelow/Maps/Map_Main', '/Game/Medieval/Scene/FC_Map_Medieval')
$mutex = [System.Threading.Mutex]::new($false, 'Local\DarkerRun-M1-QA')
$locked = $false

try {
    try { $locked = $mutex.WaitOne(0) }
    catch [System.Threading.AbandonedMutexException] { $locked = $true }
    if (-not $locked) { throw 'Another M1 QA run is in progress.' }

    $runId = '.run-' + [guid]::NewGuid().ToString('N')
    $staging = Join-Path $output $runId
    New-Item -ItemType Directory -Path $staging -Force | Out-Null
    $logPath = Join-Path $output 'runtime.log'
    $runtimeUser = Join-Path $root 'Saved\M1\QAUser'
    New-Item -ItemType Directory -Path $runtimeUser -Force | Out-Null
    $report = [ordered]@{
        passed = $false
        startedUtc = [datetime]::UtcNow.ToString('o')
        runId = $runId
        desktop = $desktop
        isolatedDesktopVerified = $false
        processId = $null
        processExited = $false
        exitCode = $null
        forcedStop = $false
        selectedGPU = $null
        screenshots = @()
        errors = @()
        log = 'QA/M1/runtime.log'
    }

    $game = $null
    $zen = $null
    try {
        if (-not $desktop -or -not $env:DARKERRUN_QA_PYTHONW) {
            throw 'Run via python Scripts/run_qa_background.py Scripts/verify_m1.ps1.'
        }
        $probe = Start-Process -FilePath $env:DARKERRUN_QA_PYTHONW -WindowStyle Hidden -PassThru -Wait `
            -ArgumentList ('"{0}" --check-desktop {1}' -f (Join-Path $PSScriptRoot 'run_qa_background.py'), $desktop)
        $report.isolatedDesktopVerified = $probe.ExitCode -eq 0
        $probe.Dispose()
        if (-not $report.isolatedDesktopVerified) { throw 'The GUI child did not inherit the private QA desktop.' }

        $env:TEMP = $runtimeUser
        $env:TMP = $runtimeUser
        [Environment]::SetEnvironmentVariable('UE-LocalDataCachePath', (Join-Path $root 'DerivedDataCache'), 'Process')
        $ddcArgs = @('-NoZenAutoLaunch', '-ddc=InstalledNoZenLocalFallback')
        $zenCache = Join-Path $root 'Saved\M1\ZenCache'
        if (Test-Path -LiteralPath (Join-Path $zenCache 'root_manifest') -PathType Leaf) {
            $listener = [Net.Sockets.TcpListener]::new([Net.IPAddress]::Loopback, 0)
            $listener.Start()
            try { $port = $listener.LocalEndpoint.Port }
            finally { $listener.Stop() }
            $zen = Start-Process -FilePath (Join-Path (Split-Path -Parent $editor) 'zenserver.exe') `
                -ArgumentList "--port $port --data-dir `"$zenCache`" --http asio --http-forceloopback --owner-pid $PID --quiet" `
                -WorkingDirectory $zenCache -PassThru -WindowStyle Hidden
            $report.cacheProcessId = $zen.Id
            $ready = $false
            for ($retry = 0; $retry -lt 25 -and -not $zen.HasExited; $retry++) {
                try {
                    $ready = (Invoke-WebRequest -UseBasicParsing -Uri "http://127.0.0.1:$port/health/ready" -TimeoutSec 1).StatusCode -eq 200
                    if ($ready) { break }
                } catch { Start-Sleep -Milliseconds 200 }
            }
            if (-not $ready) { throw 'Project-local Zen cache did not start.' }
            $ddcArgs = @("-NoZenAutoLaunch=127.0.0.1:$port")
        }
        $gameArgs = @(
            ('"{0}"' -f $project), $maps[0], '-game', '-windowed', '-ResX=1920', '-ResY=1080',
            '-ForceRes', '-RenderOffscreen', '-NoSplash', '-Unattended', '-NoCrashDialog',
            '-ExecCmds=DisableAllScreenMessages', '-notraceserver',
            '-DarkerM1QA', ('-UserDir="{0}"' -f $runtimeUser),
            ('-M1Output="{0}"' -f $staging), ('-abslog="{0}"' -f $logPath)
        ) + $ddcArgs
        if ($CapturePreviewSources) { $gameArgs += '-M1PreviewSources' }
        $game = Start-Process -FilePath $editor -ArgumentList $gameArgs -WorkingDirectory $root -WindowStyle Hidden -PassThru
        $report.processId = $game.Id
        if (-not $game.WaitForExit($TimeoutSeconds * 1000)) { throw "Unreal timed out after $TimeoutSeconds seconds." }
    } catch {
        $report.errors += $_.Exception.Message
    } finally {
        if ($null -ne $game) {
            if (-not $game.HasExited) {
                $report.forcedStop = $true
                $game.Kill()
            }
            $report.processExited = $game.WaitForExit(15000)
            if ($report.processExited) { $report.exitCode = $game.ExitCode }
            $game.Dispose()
        }
        if ($null -ne $zen) {
            if (-not $zen.HasExited) { $zen.Kill() }
            $report.cacheProcessExited = $zen.WaitForExit(5000)
            if (-not $report.cacheProcessExited) { $report.errors += 'Project-local cache process remained active.' }
            $zen.Dispose()
        }
    }

    $report.processRemaining = $report.processId -and [bool](Get-Process -Id $report.processId -ErrorAction SilentlyContinue)
    if (-not $report.processExited -or $report.exitCode -ne 0 -or $report.forcedStop -or $report.processRemaining) {
        $report.errors += 'Unreal did not exit normally with zero residual game process.'
    }

    $log = ''
    if (Test-Path -LiteralPath $logPath -PathType Leaf) {
        $candidate = [string](Get-Content -Raw -Encoding UTF8 -LiteralPath $logPath)
        if ($candidate.Contains($runId)) { $log = $candidate }
    }
    if (-not $log) { $report.errors += 'The runtime log does not identify this run.' }

    $loaded = [regex]::Matches($log, 'LogLoad: LoadMap: (/Game/[^?\s]+)') | ForEach-Object { $_.Groups[1].Value }
    $report.loadedMaps = @($loaded)
    $expected = @($maps[0], $maps[1], $maps[0], $maps[2], $maps[0])
    if (($report.loadedMaps -join '|') -ne ($expected -join '|')) { $report.errors += 'Map travel sequence differs from the M1 route.' }

    $markers = @('M1 hideout tier 1:', 'M1 QA preview 2', 'M1 QA preview 3', 'M1 QA Slate pointer hover DepthsCard',
                 'M1 QA Slate pointer hover VillageCard', 'M1 selected /Game/DepthsBelow/Maps/Map_Main',
                 'M1 selected /Game/Medieval/Scene/FC_Map_Medieval', 'DarkerRun UI font:', 'Dungeon duel ready',
                 'M1 QA live duel defeat', 'M1 QA opened permanent stash and restored input',
                 'M1 QA village outdoors grounded', 'M1 QA return controls moved',
                 "M1 mode $($maps[0]) GI=1 Reflections=1", "M1 mode $($maps[1]) GI=0 Reflections=2",
                 "M1 mode $($maps[2]) GI=1 Reflections=1")
    $report.requiredMarkers = [ordered]@{}
    foreach ($marker in $markers) {
        $report.requiredMarkers[$marker] = $log.Contains($marker)
        if (-not $report.requiredMarkers[$marker]) { $report.errors += "Missing log marker: $marker" }
    }

    $patterns = [ordered]@{
        FatalError = 'Fatal error'
        Ensure = 'ensure condition'
        MissingPackage = 'Failed to load.*(?:package|asset)|Can''t find file|Couldn''t find file for package|Failed to find object'
        UMG = 'LogUMG: Error:|LogSlate: Error:|No delegate property|DarkerRun UI:'
        OtherErrors = 'Log\w+: Error:'
    }
    $report.prohibitedLogCounts = [ordered]@{}
    foreach ($entry in $patterns.GetEnumerator()) {
        $count = [regex]::Matches($log, $entry.Value, 'IgnoreCase').Count
        $report.prohibitedLogCounts[$entry.Key] = $count
        if ($count) { $report.errors += "Found $count log matches for $($entry.Key)" }
    }
    $report.logWarnings = @($log -split '\r?\n' | Where-Object { $_ -match 'Log\w+: Warning:' })
    $report.logErrors = @($log -split '\r?\n' | Where-Object { $_ -match 'Log\w+: Error:' })
    $selected = [regex]::Match($log, 'LogD3D12RHI: Chosen D3D12 Adapter Id = (\d+)')
    if ($selected.Success) {
        $adapter = [regex]::Match($log, ('LogD3D12RHI: Found D3D12 adapter ' +
            $selected.Groups[1].Value + ': ([^\r\n]+?) \(VendorId: ([0-9a-fA-F]+),'))
        $report.selectedGPU = $adapter.Groups[1].Value
    }
    if ($report.selectedGPU -notmatch 'RTX 5070') { $report.errors += 'Selected D3D12 hardware is not the RTX 5070.' }

    Add-Type -AssemblyName System.Drawing
    if ($CapturePreviewSources) {
        $previewDir = Join-Path $output 'preview_sources'
        New-Item -ItemType Directory -Path $previewDir -Force | Out-Null
        foreach ($preview in @(
            @{source = 'source_depths.png'; name = 'T_DepthsBelow.png'; cropY = 162},
            @{source = 'source_village.png'; name = 'T_ChurchVillage.png'; cropY = 195}
        )) {
            try {
                $source = [Drawing.Bitmap]::new((Join-Path $staging $preview.source))
                try {
                    $crop = [Drawing.Bitmap]::new(960, 320)
                    try {
                        $canvas = [Drawing.Graphics]::FromImage($crop)
                        try {
                            $canvas.InterpolationMode = [Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
                            $rect = [Drawing.Rectangle]::new(0, 0, 960, 320)
                            $canvas.DrawImage($source, $rect, 0, $preview.cropY, 1920, 640, [Drawing.GraphicsUnit]::Pixel)
                        } finally { $canvas.Dispose() }
                        $crop.Save((Join-Path $previewDir $preview.name), [Drawing.Imaging.ImageFormat]::Png)
                    } finally { $crop.Dispose() }
                } finally { $source.Dispose() }
                Remove-Item -LiteralPath (Join-Path $staging $preview.source)
            } catch { $report.errors += "Preview capture failed: $($preview.source). $($_.Exception.Message)" }
        }
    }
    foreach ($name in $names) {
        try {
            $file = Get-Item -LiteralPath (Join-Path $staging $name)
            $bitmap = [System.Drawing.Bitmap]::new($file.FullName)
            try {
                $capture = [ordered]@{
                    file = $name
                    width = $bitmap.Width
                    height = $bitmap.Height
                    bytes = $file.Length
                    sha256 = (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash
                }
                $report.screenshots += $capture
                if ($bitmap.RawFormat.Guid -ne [System.Drawing.Imaging.ImageFormat]::Png.Guid -or
                    $capture.width -ne 1920 -or $capture.height -ne 1080) {
                    $report.errors += "Unexpected screenshot size or format: $name"
                }
            } finally { $bitmap.Dispose() }
        } catch { $report.errors += "${name}: $($_.Exception.Message)" }
    }
    if (@($report.screenshots.sha256 | Select-Object -Unique).Count -ne $names.Count) {
        $report.errors += 'Expected six distinct screenshots from this run.'
    }
    foreach ($name in $inspection) {
        if (-not (Test-Path -LiteralPath (Join-Path $staging $name) -PathType Leaf)) {
            $report.errors += "Missing inspection screenshot: $name"
        }
    }
    if (-not $report.errors.Count) {
        foreach ($name in $names) {
            Move-Item -LiteralPath (Join-Path $staging $name) -Destination (Join-Path $output $name) -Force
        }
        $inspectionDir = Join-Path $output 'inspection'
        New-Item -ItemType Directory -Path $inspectionDir -Force | Out-Null
        foreach ($name in $inspection) {
            Move-Item -LiteralPath (Join-Path $staging $name) -Destination (Join-Path $inspectionDir $name) -Force
        }
        $report.inspection = @($inspection | ForEach-Object { "inspection/$_" })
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
