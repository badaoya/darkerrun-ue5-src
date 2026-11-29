param([ValidateRange(30, 1800)] [int] $TimeoutSeconds = 350)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$editor = Join-Path (Split-Path -Parent $root) 'UE_5.5\Engine\Binaries\Win64\UnrealEditor.exe'
$output = Join-Path $root 'QA\M2'
$profile = 'm2-' + [guid]::NewGuid().ToString('N')
$staging = Join-Path $output $profile
$runtimeUser = Join-Path $root ('Saved\M2\QAUser\' + $profile)
$desktop = $env:DARKERRUN_QA_DESKTOP
$report = [ordered]@{
    passed = $false
    profile = $profile
    desktop = $desktop
    isolatedDesktopVerified = $false
    startedUtc = [datetime]::UtcNow.ToString('o')
    processes = @()
    screenshots = @()
    assertions = [ordered]@{}
    prohibitedLogCounts = [ordered]@{}
    errors = @()
}
$mutex = [Threading.Mutex]::new($false, 'Local\DarkerRun-M2-QA')
$locked = $false
$zen = $null

try {
    try { $locked = $mutex.WaitOne(0) } catch [Threading.AbandonedMutexException] { $locked = $true }
    if (-not $locked) { throw 'Another M2 QA run is in progress.' }
    New-Item -ItemType Directory -Path $staging, $runtimeUser -Force | Out-Null

    if (-not $desktop -or -not $env:DARKERRUN_QA_PYTHONW) {
        throw 'Run via python Scripts/run_qa_background.py Scripts/verify_m2.ps1.'
    }
    $probe = Start-Process -FilePath $env:DARKERRUN_QA_PYTHONW -WindowStyle Hidden -PassThru -Wait `
        -ArgumentList ('"{0}" --check-desktop {1}' -f (Join-Path $PSScriptRoot 'run_qa_background.py'), $desktop)
    $report.isolatedDesktopVerified = $probe.ExitCode -eq 0
    $probe.Dispose()
    if (-not $report.isolatedDesktopVerified) { throw 'The GUI child did not inherit the private desktop.' }

    $env:TEMP = $runtimeUser
    $env:TMP = $runtimeUser
    [Environment]::SetEnvironmentVariable('UE-LocalDataCachePath', (Join-Path $root 'DerivedDataCache'), 'Process')
    $ddcArgs = @('-NoZenAutoLaunch', '-ddc=InstalledNoZenLocalFallback')
    $zenCache = Join-Path $root 'Saved\M1\ZenCache'
    if (Test-Path -LiteralPath (Join-Path $zenCache 'root_manifest') -PathType Leaf) {
        $listener = [Net.Sockets.TcpListener]::new([Net.IPAddress]::Loopback, 0)
        $listener.Start()
        try { $port = $listener.LocalEndpoint.Port } finally { $listener.Stop() }
        $zen = Start-Process -FilePath (Join-Path (Split-Path -Parent $editor) 'zenserver.exe') `
            -ArgumentList ('--port {0} --data-dir "{1}" --http asio --http-forceloopback --owner-pid {2} --quiet' -f $port, $zenCache, $PID) `
            -WorkingDirectory $zenCache -PassThru -WindowStyle Hidden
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

    $maps = @('/Game/Hideout/Maps/Hideout', '/Game/DepthsBelow/Maps/Map_Main', '/Game/Hideout/Maps/Hideout')
    $forbidden = [ordered]@{
        FatalError = 'Fatal error'
        Ensure = 'ensure condition'
        UMGBinding = 'LogUMG: Error:|LogSlate: Error:|No delegate property|DarkerRun UI:'
        MissingAssets = 'Failed to load.*(?:package|asset)|Can''t find file|Couldn''t find file for package|Failed to find object'
        RuntimeError = 'Log\w+: Error:'
    }
    foreach ($pattern in $forbidden.Keys) { $report.prohibitedLogCounts[$pattern] = 0 }

    foreach ($phase in @('extract', 'death', 'village')) {
        $expectedMaps = $maps
        if ($phase -eq 'village') {
            $expectedMaps = @($maps[0], '/Game/Medieval/Scene/FC_Map_Medieval', $maps[2])
        }
        $phaseLog = Join-Path $staging "$phase.log"
        $child = [ordered]@{
            phase = $phase
            pid = $null
            normalExit = $false
            residual = $false
            exitCode = $null
            selectedGPU = $null
            maps = @()
            log = "QA/M2/$profile/$phase.log"
        }
        $report.processes += $child
        $gameArgs = @(
            ('"{0}"' -f (Join-Path $root 'DarkerRun.uproject')), $maps[0],
            '-game', '-windowed', '-ResX=1920', '-ResY=1080', '-ForceRes', '-RenderOffscreen', '-NoSplash',
            '-Unattended', '-NoCrashDialog', '-notraceserver', '-ExecCmds="DisableAllScreenMessages"',
            '-DarkerM2QA', "-M2Phase=$phase", "-M2Profile=$profile", ('-M2Output="{0}"' -f $staging),
            ('-UserDir="{0}"' -f $runtimeUser), ('-abslog="{0}"' -f $phaseLog)
        ) + $ddcArgs
        $game = $null
        try {
            $game = Start-Process -FilePath $editor -ArgumentList $gameArgs -WorkingDirectory $root -WindowStyle Hidden -PassThru
            $child.pid = $game.Id
            if (-not $game.WaitForExit($TimeoutSeconds * 1000)) { throw "Unreal timed out in $phase." }
            $child.exitCode = $game.ExitCode
            $child.normalExit = $game.ExitCode -eq 0
        } catch {
            $report.errors += $_.Exception.Message
        } finally {
            if ($null -ne $game) {
                if (-not $game.HasExited) { $game.Kill() }
                [void]$game.WaitForExit(15000)
                $game.Dispose()
                $child.residual = [bool](Get-Process -Id $child.pid -ErrorAction SilentlyContinue)
            }
        }
        if (-not $child.normalExit -or $child.residual) { $report.errors += "$phase did not exit normally with zero residual process." }
        if (-not (Test-Path -LiteralPath $phaseLog -PathType Leaf)) { throw "Missing $phase runtime log." }
        $log = [string](Get-Content -LiteralPath $phaseLog -Encoding UTF8 -Raw)
        if (-not $log.Contains("M2 QA phase=$phase profile=$profile")) { $report.errors += "$phase runtime did not identify this profile." }
        $child.maps = @([regex]::Matches($log, 'LogLoad: LoadMap: (/Game/[^?\s]+)') | ForEach-Object { $_.Groups[1].Value })
        if (($child.maps -join '|') -ne ($expectedMaps -join '|')) { $report.errors += "$phase map travel sequence differs." }

        $selected = [regex]::Match($log, 'LogD3D12RHI: Chosen D3D12 Adapter Id = (\d+)')
        if ($selected.Success) {
            $adapter = [regex]::Match($log, ('LogD3D12RHI: Found D3D12 adapter ' + $selected.Groups[1].Value + ': ([^\r\n]+?) \(VendorId:'))
            $child.selectedGPU = $adapter.Groups[1].Value
        }
        if ($child.selectedGPU -notmatch 'RTX 5070') { $report.errors += "$phase did not use the RTX 5070." }

        foreach ($pattern in $forbidden.Keys) {
            $count = [regex]::Matches($log, $forbidden[$pattern], 'IgnoreCase').Count
            $report.prohibitedLogCounts[$pattern] += $count
            if ($count) { $report.errors += "$phase produced $count matches for $pattern." }
        }
        foreach ($marker in [regex]::Matches($log, 'M2 ASSERT (\w+) *([^\r\n]*)')) {
            $evidence = [ordered]@{ passed = $true; phase = $phase }
            foreach ($pair in [regex]::Matches($marker.Groups[2].Value, '(\w+)=([^\s]+)')) {
                $number = 0.0
                $value = $pair.Groups[2].Value
                if ([double]::TryParse($value, [Globalization.NumberStyles]::Float, [Globalization.CultureInfo]::InvariantCulture, [ref]$number)) {
                    $value = $number
                }
                $evidence[$pair.Groups[1].Value] = $value
            }
            $report.assertions[$marker.Groups[1].Value] = $evidence
        }
        if (-not $child.normalExit -or $child.residual) { break }
    }

    $required = @('LootGridAndIcons', 'SlateDragRotatePouch', 'FieldBreakQuantities', 'LiveWeightSlowdown',
        'BandageHealing', 'ExitCountdownCancelAndResume', 'ExtractionCommitted', 'HideoutOpenQuantities',
        'RunIdReplayIdempotent', 'DeathRunLoadout', 'DeathPreservedPouchGuidAndWarehouse', 'FullWarehouseGrid',
        'StarterDoubleClickOnce', 'VillageSilverFieldBreak', 'VillageLootAndExtraction', 'RealHideoutUpgrade')
    foreach ($name in $required) {
        if (-not $report.assertions.Contains($name)) {
            $report.assertions[$name] = [ordered]@{ passed = $false }
            $report.errors += "Missing runtime assertion $name."
        }
    }
    if ($report.assertions.ExtractionCommitted.runId -ne $report.assertions.RunIdReplayIdempotent.runId) {
        $report.errors += 'The replay RunID does not match the completed extraction.'
    }
    if ($report.assertions.SlateDragRotatePouch.guid -ne $report.assertions.DeathPreservedPouchGuidAndWarehouse.pouchGuid) {
        $report.errors += 'The protected item GUID differs across process restart and death.'
    }

    Add-Type -AssemblyName System.Drawing
    $names = @('01_dungeon_loot_overlay.png', '02_field_break_confirm.png', '02a_field_break_result.png',
        '03_extraction_progress.png', '04_hideout_extract_summary.png', '05_hideout_open_reliquary.png',
        '06_death_loss_summary.png', '07_hideout_after_death_and_starter.png', '07a_hideout_before_starter.png',
        '08_hideout_real_upgrade.png', '09_expanded_pouch_tab.png')
    foreach ($name in $names) {
        $file = Join-Path $staging $name
        if (-not (Test-Path -LiteralPath $file -PathType Leaf)) { $report.errors += "Missing screenshot $name."; continue }
        $image = [Drawing.Bitmap]::new($file)
        try {
            if ($image.Width -ne 1920 -or $image.Height -ne 1080) { $report.errors += "Unexpected dimensions in $name." }
            $report.screenshots += [ordered]@{
                name = $name; width = $image.Width; height = $image.Height
                path = "QA/M2/$profile/$name"
                sha256 = (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash
            }
        } finally { $image.Dispose() }
        Copy-Item -LiteralPath $file -Destination (Join-Path $output $name) -Force
    }

    $profilePath = Join-Path $root ("Saved\M2\Profiles\" + $profile)
    $report.slots = @(Get-ChildItem -LiteralPath $profilePath -Filter 'DarkerRunSlot0_?.sav' -File | Select-Object Name,Length)
    if ($report.slots.Count -ne 2) { $report.errors += 'The isolated profile does not contain both generations.' }
} catch {
    $report.errors += $_.Exception.Message
} finally {
    if ($null -ne $zen) {
        if (-not $zen.HasExited) { $zen.Kill() }
        $report.cacheProcessExited = $zen.WaitForExit(10000)
        if (-not $report.cacheProcessExited) { $report.errors += 'Project-local Zen process remained active.' }
        $zen.Dispose()
    }
    if ($locked) {
        $report.completedUtc = [datetime]::UtcNow.ToString('o')
        $report.passed = $report.errors.Count -eq 0 -and $report.processes.Count -eq 3
        $report | ConvertTo-Json -Depth 9 | Set-Content -LiteralPath (Join-Path $output 'report.json') -Encoding UTF8
        $mutex.ReleaseMutex()
    }
    $mutex.Dispose()
}
if ($report.errors.Count) {
    Write-Host ($report.errors -join [Environment]::NewLine)
    exit 1
}
Write-Host "M2 QA passed. Evidence is in $output."
