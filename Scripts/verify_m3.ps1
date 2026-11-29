param(
    [ValidateSet('all', 'dungeon', 'village')] [string] $Phase = 'all',
    [ValidateRange(30, 1800)] [int] $TimeoutSeconds = 420,
    [switch] $ProbeOnly
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$editor = Join-Path (Split-Path -Parent $root) 'UE_5.5\Engine\Binaries\Win64\UnrealEditor.exe'
$id = 'm3-' + [guid]::NewGuid().ToString('N').Substring(0, 12)
$out = Join-Path $root 'QA\M3'
$run = Join-Path $out $id
$runtimeUser = Join-Path $root "Saved\M3\QAUser\$id"
$desktop = $env:DARKERRUN_QA_DESKTOP
$report = [ordered]@{ passed=$false; run=$id; startedUtc=[datetime]::UtcNow.ToString('o'); probeOnly=[bool]$ProbeOnly;
    desktop=$desktop; isolatedDesktopVerified=$false; phases=@(); videos=@(); regressions=[ordered]@{}; errors=@() }
$zen = $null
$mutex = [Threading.Mutex]::new($false, 'Local\DarkerRun-M3-QA')
$locked = $false

function Invoke-Game($GameArgs, $LogPath) {
    $proc = Start-Process -FilePath $editor -WorkingDirectory $root -WindowStyle Hidden -ArgumentList $GameArgs -PassThru
    $info = [ordered]@{ pid=$proc.Id; exitCode=$null; residual=$true; log=$LogPath }
    try {
        if (-not $proc.WaitForExit($TimeoutSeconds * 1000)) { throw "Timed out. See $LogPath" }
        $info.exitCode = $proc.ExitCode
    } finally {
        if (-not $proc.HasExited) { $proc.Kill() }
        $proc.WaitForExit(10000) | Out-Null
        $info.residual = [bool](Get-Process -Id $info.pid -ErrorAction SilentlyContinue)
        $proc.Dispose()
    }
    return $info
}

try {
    try { $locked = $mutex.WaitOne(0) } catch [Threading.AbandonedMutexException] { $locked = $true }
    if (-not $locked) { throw 'Another M3 verification is in progress.' }
    New-Item -ItemType Directory -Path $run, $runtimeUser -Force | Out-Null
    if (-not $desktop -or -not $env:DARKERRUN_QA_PYTHONW) { throw 'Run via python Scripts/run_qa_background.py Scripts/verify_m3.ps1.' }
    $probe = Start-Process -FilePath $env:DARKERRUN_QA_PYTHONW -WindowStyle Hidden -Wait -PassThru `
        -ArgumentList ('"{0}" --check-desktop {1}' -f (Join-Path $PSScriptRoot 'run_qa_background.py'), $desktop)
    $report.isolatedDesktopVerified = $probe.ExitCode -eq 0
    $probe.Dispose()
    if (-not $report.isolatedDesktopVerified) { throw 'Isolated desktop verification failed.' }
    $checkpoint = $null
    if ($Phase -eq 'all' -and -not $ProbeOnly) {
        $checkpointRoot = Join-Path $out 'Checkpoint'
        $prior = @(Get-ChildItem -LiteralPath $checkpointRoot -Directory -ErrorAction SilentlyContinue | ForEach-Object Name)
        & powershell.exe -NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot 'verify_m3_axe_checkpoint.ps1')
        if ($LASTEXITCODE) { throw 'The fresh GreatAxe checkpoint failed.' }
        $checkpoint = (Get-ChildItem -LiteralPath $checkpointRoot -Directory | Where-Object Name -NotIn $prior | Select-Object -First 1).FullName
        if (-not $checkpoint) { throw 'The GreatAxe checkpoint did not produce evidence.' }
        Copy-Item -LiteralPath (Join-Path $checkpoint 'fp_114.png') -Destination (Join-Path $run '01_axe_first_person.png')
        Copy-Item -LiteralPath (Join-Path $checkpoint 'tp_054.png') -Destination (Join-Path $run '01_axe_third_person.png')
        $report.axeCheckpoint = $checkpoint
    }
    $env:TEMP = $runtimeUser
    $env:TMP = $runtimeUser
    [Environment]::SetEnvironmentVariable('UE-LocalDataCachePath', (Join-Path $root 'DerivedDataCache'), 'Process')
    $ddc = @('-NoZenAutoLaunch', '-ddc=InstalledNoZenLocalFallback')
    $cache = Join-Path $root 'Saved\M1\ZenCache'
    if (Test-Path -LiteralPath (Join-Path $cache 'root_manifest')) {
        $listener = [Net.Sockets.TcpListener]::new([Net.IPAddress]::Loopback, 0)
        $listener.Start()
        try { $port = $listener.LocalEndpoint.Port } finally { $listener.Stop() }
        $zen = Start-Process -FilePath (Join-Path (Split-Path -Parent $editor) 'zenserver.exe') `
            -ArgumentList ('--port {0} --data-dir "{1}" --http asio --http-forceloopback --owner-pid {2} --quiet' -f $port,$cache,$PID) `
            -WindowStyle Hidden -WorkingDirectory $cache -PassThru
        $ready = $false
        for ($retry = 0; $retry -lt 25 -and -not $zen.HasExited; $retry++) {
            try {
                $ready = (Invoke-WebRequest -UseBasicParsing "http://127.0.0.1:$port/health/ready" -TimeoutSec 1).StatusCode -eq 200
                if ($ready) { break }
            } catch { Start-Sleep -Milliseconds 200 }
        }
        if (-not $ready) { throw 'Project-local Zen cache did not start.' }
        $ddc = @("-NoZenAutoLaunch=127.0.0.1:$port")
    }

    $base = @(
        ('"{0}"' -f (Join-Path $root 'DarkerRun.uproject')), '-NoSplash', '-Unattended', '-NoCrashDialog', '-notraceserver',
        ('-UserDir="{0}"' -f $runtimeUser)
    ) + $ddc
    $phases = if ($Phase -eq 'all') { @('dungeon', 'village', 'resume') } else { @($Phase) }
    Add-Type -AssemblyName System.Drawing
    foreach ($label in $phases) {
        $staging = Join-Path $run $label
        New-Item -ItemType Directory -Path (Join-Path $staging 'frames') -Force | Out-Null
        $log = Join-Path $staging 'runtime.log'
        $profile = if ($label -eq 'resume') { "$id-dungeon" } else { "$id-$label" }
        $args = $base + @('/Game/Hideout/Maps/Hideout', '-game', '-windowed', '-ResX=1920', '-ResY=1080',
            '-ForceRes', '-RenderOffscreen', '-ExecCmds=DisableAllScreenMessages', '-DarkerM3QA', "-M3Phase=$label",
            "-M3Profile=$profile", ('-M3Output="{0}"' -f $staging), ('-abslog="{0}"' -f $log))
        if ($ProbeOnly) { $args += '-M3NoVideo' }
        $result = Invoke-Game $args $log
        $report.phases += $result
        $runtime = Get-Content -LiteralPath $log -Encoding UTF8 -Raw
        $chosen = [regex]::Match($runtime, 'LogD3D12RHI: Chosen D3D12 Adapter Id = (\d+)')
        $result.gpu5070 = $chosen.Success -and $runtime -match ('LogD3D12RHI: Found D3D12 adapter ' + $chosen.Groups[1].Value + ': NVIDIA GeForce RTX 5070')
        $result.scenarioPassed = $runtime.Contains("M3 QA $label PASS:")
        $result.prohibited = [regex]::Matches($runtime, '(?im)^.*(?:Fatal error|ensure condition|skeleton mismatch|Log\w+: Error:).*$').Count
        $result.screenshots = @()
        foreach ($file in Get-ChildItem -LiteralPath $staging -Filter '*.png') {
            $bitmap = [Drawing.Bitmap]::new($file.FullName)
            try {
                $result.screenshots += @{file=$file.Name; width=$bitmap.Width; height=$bitmap.Height; sha256=(Get-FileHash -LiteralPath $file.FullName).Hash}
                if ($bitmap.Width -ne 1920 -or $bitmap.Height -ne 1080) { $report.errors += "Unexpected capture size in $($file.Name)." }
            } finally { $bitmap.Dispose() }
        }
        $required = if ($label -eq 'dungeon') { @('02_sword_guard_deflect.png', '03_axe_hit_and_guardbreak.png', '03b_axe_breaks_raised_shield.png', '04_corpse_loot_container.png') }
            elseif ($label -eq 'village') { @('05_village_raider_combat.png') } else { @() }
        foreach ($name in $required) { if (-not (Test-Path -LiteralPath (Join-Path $staging $name))) { $report.errors += "Missing $name." } }
        if ($result.exitCode -or $result.residual -or -not $result.gpu5070 -or -not $result.scenarioPassed -or $result.prohibited) {
            $report.errors += "$label failed. See $log"
        }
        if (-not $ProbeOnly -and $label -eq 'dungeon' -and $result.scenarioPassed) {
            $encode = @((Join-Path $PSScriptRoot 'encode_m3_combat_video.py'), (Join-Path $staging 'frames'), $run)
            if ($checkpoint) { $encode += @('--checkpoint', $checkpoint) }
            & python @encode
            if ($LASTEXITCODE) { $report.errors += 'Combat video encoding failed.' }
            else {
                foreach ($kind in 'real_time','slowmo') {
                    $file = Get-Item -LiteralPath (Join-Path $run "combat_dual_weapon_$kind.mp4")
                    $report.videos += @{file=$file.Name; bytes=$file.Length; sha256=(Get-FileHash -LiteralPath $file.FullName).Hash}
                }
            }
        }
    }

    if ($Phase -eq 'all' -and -not $ProbeOnly) {
        $testLog = Join-Path $run 'm2-automation.log'
        $test = Invoke-Game ($base + @('/Game/Hideout/Maps/Hideout', '-game', '-nullrhi', '-nosound', '-DarkerTransientSave',
            '-NoLoadingScreen', '-ExecCmds="Automation RunTests DarkerRun.M2"',
            '-TestExit="Automation Test Queue Empty"', ('-abslog="{0}"' -f $testLog))) $testLog
        $checks = @(Select-String -LiteralPath $testLog -Encoding UTF8 -Pattern 'Test Completed.*Result=\{(?:Success|\u6210\u529f)\}.*DarkerRun\.M2\.')
        $test.passed = $test.exitCode -eq 0 -and -not $test.residual -and $checks.Count -eq 5
        $test.successfulTests = $checks.Count
        $report.regressions.automation = $test
        if (-not $test.passed) { $report.errors += "M2 automation verification failed in $testLog." }
        if ($zen -and -not $zen.HasExited) { $zen.Kill(); $zen.WaitForExit(10000) | Out-Null }
        foreach ($milestone in @('m1', 'm2')) {
            $regression = Join-Path $PSScriptRoot "verify_$milestone.ps1"
            & powershell.exe -NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -File $regression
            $exit = $LASTEXITCODE
            $reportCopy = Join-Path $run "$milestone-report.json"
            Copy-Item -LiteralPath (Join-Path $root "QA/$($milestone.ToUpperInvariant())/report.json") -Destination $reportCopy
            $report.regressions[$milestone] = @{ exitCode=$exit; report=$reportCopy }
            if ($exit) { $report.errors += "$milestone regression failed." }
        }
    }
} catch {
    $report.errors += $_.Exception.Message
} finally {
    if ($zen) {
        if (-not $zen.HasExited) { $zen.Kill() }
        if (-not $zen.WaitForExit(10000)) { $report.errors += 'Zen process stayed active.' }
        $zen.Dispose()
    }
    $report.passed = -not $report.errors.Count
    $report.finishedUtc = [datetime]::UtcNow.ToString('o')
    if ($locked) {
        $report | ConvertTo-Json -Depth 8 | Set-Content -Encoding UTF8 -LiteralPath (Join-Path $run 'report.json')
        if ($Phase -eq 'all' -and -not $ProbeOnly) {
            $report | ConvertTo-Json -Depth 8 | Set-Content -Encoding UTF8 -LiteralPath (Join-Path $out 'report.json')
            if ($report.passed) {
                foreach ($label in @('dungeon','village')) {
                    Get-ChildItem -LiteralPath (Join-Path $run $label) -Filter '*.png' | Copy-Item -Destination $out
                }
                Get-ChildItem -LiteralPath $run -Filter '*.mp4' | Copy-Item -Destination $out
                Get-ChildItem -LiteralPath $run -Filter '01_*.png' | Copy-Item -Destination $out
            }
        }
        $mutex.ReleaseMutex()
    }
    $mutex.Dispose()
}
if (-not $report.passed) { exit 1 }
