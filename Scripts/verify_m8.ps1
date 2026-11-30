param(
    [ValidateSet('all','ui','combat','automation','regressions')]
    [string] $Phase = 'all',
    [ValidateRange(60, 1800)] [int] $TimeoutSeconds = 480
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$editor = Join-Path (Split-Path -Parent $root) 'UE_5.5\Engine\Binaries\Win64\UnrealEditor.exe'
$id = 'm8-' + [guid]::NewGuid().ToString('N').Substring(0, 12)
$out = Join-Path $root 'QA\M8'
$run = Join-Path $out $id
$runtime = Join-Path $root "Saved\M8\QAUser\$id"
$report = [ordered]@{
    passed=$false; run=$id; phase=$Phase; desktop=$env:DARKERRUN_QA_DESKTOP
    startedUtc=[DateTime]::UtcNow.ToString('o'); isolatedDesktopVerified=$false
    scenarios=@(); tests=@(); regressions=[ordered]@{}; errors=@()
}
$mutex = [Threading.Mutex]::new($false, 'Local\DarkerRun-M8-QA')
$locked = $false
$zen = $null
$prohibited = '(?im)^.*(?:Fatal error|Ensure condition|Log\w+: Error:|Failed to (?:load|compile).*(?:Material|Texture)|SkipPackage:\s*/Game/Items/Icons\b|Default Material will be used).*$'

function Invoke-Unreal([string[]] $Arguments, [string] $Log) {
    $process = Start-Process -FilePath $editor -WorkingDirectory $root -ArgumentList $Arguments -WindowStyle Hidden -PassThru
    try {
        $finished = $process.WaitForExit(1000 * $TimeoutSeconds)
        $code = if ($finished) { $process.ExitCode } else { 124 }
    } finally {
        if (-not $process.HasExited) { $process.Kill(); $process.WaitForExit(10000) | Out-Null }
        $process.Dispose()
    }
    $content = if (Test-Path -LiteralPath $Log) { Get-Content -LiteralPath $Log -Raw -Encoding UTF8 } else { '' }
    $chosen = [regex]::Match($content, 'LogD3D12RHI: Chosen D3D12 Adapter Id = (\d+)')
    return [ordered]@{
        log=$Log; exitCode=$code; timedOut=(-not $finished)
        prohibited=@([regex]::Matches($content, $prohibited) | ForEach-Object Value)
        gpu5070=($chosen.Success -and $content -match ('LogD3D12RHI: Found D3D12 adapter ' +
            $chosen.Groups[1].Value + ': NVIDIA GeForce RTX 5070'))
        text=$content
    }
}

try {
    try { $locked = $mutex.WaitOne(0) } catch [Threading.AbandonedMutexException] { $locked = $true }
    if (-not $locked) { throw 'Another M8 QA run is active.' }
    New-Item -ItemType Directory -Path $run, $runtime -Force | Out-Null
    if (-not $env:DARKERRUN_QA_DESKTOP -or -not $env:DARKERRUN_QA_PYTHONW) {
        throw 'Launch with python Scripts/run_qa_background.py Scripts/verify_m8.ps1.'
    }
    $desktopArgs = '"{0}" --check-desktop {1}' -f (Join-Path $PSScriptRoot 'run_qa_background.py'), $env:DARKERRUN_QA_DESKTOP
    $probe = Start-Process -FilePath $env:DARKERRUN_QA_PYTHONW -WindowStyle Hidden -Wait -PassThru -ArgumentList $desktopArgs
    $report.isolatedDesktopVerified = $probe.ExitCode -eq 0
    $probe.Dispose()
    if (-not $report.isolatedDesktopVerified) { throw 'Private desktop verification failed.' }

    $env:TEMP = $runtime
    $env:TMP = $runtime
    [Environment]::SetEnvironmentVariable('UE-LocalDataCachePath', (Join-Path $root 'DerivedDataCache'), 'Process')
    $ddc = @('-NoZenAutoLaunch', '-ddc=InstalledNoZenLocalFallback')
    $cache = Join-Path $root 'Saved\M1\ZenCache'
    if ($Phase -ne 'regressions' -and (Test-Path -LiteralPath (Join-Path $cache 'root_manifest'))) {
        $listener = [Net.Sockets.TcpListener]::new([Net.IPAddress]::Loopback, 0)
        $listener.Start()
        try { $port = $listener.LocalEndpoint.Port } finally { $listener.Stop() }
        $zenArgs = '--port {0} --data-dir "{1}" --http asio --http-forceloopback --owner-pid {2} --quiet' -f $port, $cache, $PID
        $zen = Start-Process (Join-Path (Split-Path -Parent $editor) 'zenserver.exe') -WorkingDirectory $cache -ArgumentList $zenArgs -WindowStyle Hidden -PassThru
        $ready = $false
        for ($attempt=0; $attempt -lt 25 -and -not $zen.HasExited; ++$attempt) {
            try {
                $ready = (Invoke-WebRequest -UseBasicParsing "http://127.0.0.1:$port/health/ready" -TimeoutSec 1).StatusCode -eq 200
                if ($ready) { break }
            } catch { Start-Sleep -Milliseconds 200 }
        }
        if (-not $ready) { throw 'Project-local Zen cache did not start.' }
        $ddc = @("-NoZenAutoLaunch=127.0.0.1:$port")
    }

    $base = @(('"{0}\DarkerRun.uproject"' -f $root), '/Game/Hideout/Maps/Hideout', '-game',
        '-NoSplash', '-Unattended', '-NoCrashDialog', '-notraceserver', ('-UserDir="{0}"' -f $runtime)) + $ddc

    if ($Phase -in @('all','automation')) {
        $log = Join-Path $run 'automation.log'
        $automation = Invoke-Unreal ($base + @('-NullRHI','-NoSound','-DarkerTransientSave',
            '-ExecCmds="Automation RunTests DarkerRun."','-TestExit="Automation Test Queue Empty"',
            ('-abslog="{0}"' -f $log))) $log
        $report.tests = @($automation.text -split "\r?\n" | Where-Object { $_ -match 'Test Completed.*DarkerRun\.' })
        $successes = @($report.tests | Where-Object { $_ -match 'Result=\{(?:Success|\u6210\u529F)\}' })
        $automation.Remove('text')
        $report.automation = $automation
        if ($automation.exitCode -or $automation.prohibited.Count -or $report.tests.Count -lt 15 -or $successes.Count -ne $report.tests.Count) {
            $report.errors += "Expected at least 15 passing automation tests and a clean log. See $log"
        }
    }

    $names = @{
        ui = @('02_inventory_8slot_paperdoll.png', '03_forge_upgrade_infusion.png', '04_forge_remembrance.png',
            '05_expedition_board_v2.png', '06_bestiary_20_monsters.png')
        combat = @('01_elden_hud_boss_status_skill.png')
    }
    $scenarios = switch ($Phase) {
        all { 'ui','combat' }
        ui { 'ui' }
        combat { 'combat' }
    }
    Add-Type -AssemblyName System.Drawing
    foreach ($scenario in $scenarios) {
        $dir = Join-Path $run $scenario
        New-Item -ItemType Directory -Path (Join-Path $dir 'frames') -Force | Out-Null
        $log = Join-Path $dir 'runtime.log'
        $args = @('-dx12', '-windowed', '-ResX=1920', '-ResY=1080', '-ForceRes', '-RenderOffscreen', '-NoSound',
            '-ExecCmds=DisableAllScreenMessages', '-DarkerM8QA', "-M8Profile=$id-$scenario", ('-M8Output="{0}"' -f $dir),
            ('-abslog="{0}"' -f $log))
        if ($scenario -eq 'combat') { $args += '-M8Combat' }

        Write-Output "M8 $scenario on $id"
        $result = Invoke-Unreal ($base + $args) $log
        $result.scenario = $scenario
        $result.passed = ($result.exitCode -eq 0 -and $result.gpu5070 -and $result.prohibited.Count -eq 0 -and
            $result.text.Contains("M8 QA $scenario PASS:"))
        $result.Remove('text')
        $result.screenshots = @()
        foreach ($name in $names[$scenario]) {
            $path = Join-Path $dir $name
            if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { $result.passed = $false; continue }
            $image = [Drawing.Bitmap]::new($path)
            try {
                $result.screenshots += [ordered]@{ file=$path; width=$image.Width; height=$image.Height }
                if ($image.Width -ne 1920 -or $image.Height -ne 1080) { $result.passed = $false }
            } finally { $image.Dispose() }
        }
        if ($result.passed -and $scenario -eq 'combat') {
            & python (Join-Path $PSScriptRoot 'encode_m3_combat_video.py') (Join-Path $dir 'frames') $dir --prefix 'm8_live_combat' --frame-seconds 0.066666667
            if ($LASTEXITCODE) { $result.passed = $false }
        }
        if ($result.passed) {
            foreach ($name in $names[$scenario]) { Copy-Item -LiteralPath (Join-Path $dir $name) -Destination $out -Force }
            if ($scenario -eq 'combat') {
                Get-ChildItem -LiteralPath $dir -Filter '*.mp4' | Copy-Item -Destination $out -Force
            }
        } else { $report.errors += "M8 $scenario failed. See $log" }
        $report.scenarios += $result
    }

    if ($Phase -in @('all','regressions')) {
        if ($zen -and -not $zen.HasExited) { $zen.Kill(); $zen.WaitForExit(10000) | Out-Null }
        foreach ($milestone in @('m1','m2','m4')) {
            $script = Join-Path $PSScriptRoot "verify_$milestone.ps1"
            $phaseArgs = if ($milestone -eq 'm4') { @('-Phase', 'forge') } else { @() }
            & powershell.exe -NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -File $script @phaseArgs
            $report.regressions[$milestone] = $LASTEXITCODE
            if ($LASTEXITCODE) { $report.errors += "$milestone regression failed." }
        }
    }
} catch {
    $report.errors += $_.Exception.Message
} finally {
    if ($zen) {
        if (-not $zen.HasExited) { $zen.Kill(); $zen.WaitForExit(10000) | Out-Null }
        $zen.Dispose()
    }
    $report.passed = $report.errors.Count -eq 0
    $report.finishedUtc = [DateTime]::UtcNow.ToString('o')
    if ($locked) {
        $report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $run 'report.json') -Encoding UTF8
        if ($Phase -eq 'all') { Copy-Item -LiteralPath (Join-Path $run 'report.json') -Destination $out -Force }
        $mutex.ReleaseMutex()
    }
    $mutex.Dispose()
}
Write-Output "M8 $Phase report: $run\report.json"
if (-not $report.passed) { $report.errors | Write-Output; exit 1 }
