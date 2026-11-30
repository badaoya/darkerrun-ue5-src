param(
    [ValidateSet('all','encounters','previews','forge','multistory','prison','resume','automation','m6')] [string] $Phase = 'all',
    [string] $Profile
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$editor = Join-Path (Split-Path -Parent $root) 'UE_5.5\Engine\Binaries\Win64\UnrealEditor.exe'
$id = 'm4-' + [guid]::NewGuid().ToString('N').Substring(0, 12)
if ($Profile -and $Profile -notmatch '^m4-[a-zA-Z0-9-]+$') { throw 'Invalid M4 profile name.' }
$saveProfile = if ($Profile -and $Phase -ne 'm6') { $Profile } else { $id }
$out = Join-Path $root 'QA\M4'
$run = Join-Path $out $id
$runtime = Join-Path $root "Saved\M4\QAUser\$id"
$desktop = $env:DARKERRUN_QA_DESKTOP
$prohibitedPattern = '(?im)^.*(?:Fatal error|ensure condition|Log\w+: Error:|Failed to load.*Material|SkipPackage:\s*/Game/Items/Icons\b).*$'
$report = [ordered]@{
    passed=$false; run=$id; profile=$saveProfile; phase=$Phase; desktop=$desktop
    startedUtc=[datetime]::UtcNow.ToString('o'); isolatedDesktopVerified=$false
    phases=@(); tests=@(); regressions=[ordered]@{}; errors=@()
}
$zen = $null
$mutex = [Threading.Mutex]::new($false, 'Local\DarkerRun-M4-QA')
$locked = $false

function Invoke-Unreal([string[]] $Command, [string] $Log) {
    $proc = Start-Process -FilePath $editor -WorkingDirectory $root -ArgumentList $Command -WindowStyle Hidden -PassThru
    try {
        if (-not $proc.WaitForExit(420000)) { throw "Unreal timeout. See $Log." }
        $code = $proc.ExitCode
    } finally {
        if (-not $proc.HasExited) { $proc.Kill() }
        $proc.WaitForExit(10000) | Out-Null
        $residual = [bool](Get-Process -Id $proc.Id -ErrorAction SilentlyContinue)
        $proc.Dispose()
    }
    return [ordered]@{log=$Log; exitCode=$code; residual=$residual}
}

try {
    try { $locked = $mutex.WaitOne(0) } catch [Threading.AbandonedMutexException] { $locked = $true }
    if (-not $locked) { throw 'Another M4 verification is already running.' }
    New-Item -ItemType Directory -Path $run,$runtime -Force | Out-Null
    if ($Phase -eq 'm6') {
        if (-not $Profile) { throw 'Supply the original M4 QA profile to copy with -Profile.' }
        $profiles = Join-Path $root 'Saved\M4\Profiles'
        $source = Join-Path $profiles $Profile
        $isolatedProfile = Join-Path $profiles $saveProfile
        New-Item -ItemType Directory -Path $isolatedProfile | Out-Null
        $legacySlots = @(Get-ChildItem -LiteralPath $source -Filter 'DarkerRunSlot0_?.sav' -File)
        if (-not $legacySlots.Count) { throw 'The source M4 profile has no A/B generations.' }
        $legacySlots | Copy-Item -Destination $isolatedProfile
        $report.sourceProfile = $Profile
    }
    if (-not $desktop -or -not $env:DARKERRUN_QA_PYTHONW) {
        throw 'Run via python Scripts/run_qa_background.py Scripts/verify_m4.ps1.'
    }
    $probeArgs = '"{0}" --check-desktop {1}' -f (Join-Path $PSScriptRoot 'run_qa_background.py'), $desktop
    $probe = Start-Process -FilePath $env:DARKERRUN_QA_PYTHONW -WindowStyle Hidden -Wait -PassThru -ArgumentList $probeArgs
    $report.isolatedDesktopVerified = $probe.ExitCode -eq 0
    $probe.Dispose()
    if (-not $report.isolatedDesktopVerified) { throw 'Private desktop verification failed.' }
    $env:TEMP = $runtime
    $env:TMP = $runtime
    [Environment]::SetEnvironmentVariable('UE-LocalDataCachePath', (Join-Path $root 'DerivedDataCache'), 'Process')
    $ddc = @('-NoZenAutoLaunch', '-ddc=InstalledNoZenLocalFallback')
    $cache = Join-Path $root 'Saved\M1\ZenCache'
    if (Test-Path -LiteralPath (Join-Path $cache 'root_manifest')) {
        $listener = [Net.Sockets.TcpListener]::new([Net.IPAddress]::Loopback, 0)
        $listener.Start()
        try { $port = $listener.LocalEndpoint.Port } finally { $listener.Stop() }
        $zenArgs = '--port {0} --data-dir "{1}" --http asio --http-forceloopback --owner-pid {2} --quiet' -f $port,$cache,$PID
        $zen = Start-Process (Join-Path (Split-Path -Parent $editor) 'zenserver.exe') -WorkingDirectory $cache -ArgumentList $zenArgs -WindowStyle Hidden -PassThru
        $ready = $false
        for ($attempt=0; $attempt -lt 25 -and -not $zen.HasExited; ++$attempt) {
            try {
                $ready = (Invoke-WebRequest -UseBasicParsing "http://127.0.0.1:$port/health/ready" -TimeoutSec 1).StatusCode -eq 200
                if ($ready) { break }
            } catch { Start-Sleep -Milliseconds 200 }
        }
        if (-not $ready) { throw 'Project-local Zen cache unavailable.' }
        $ddc = @("-NoZenAutoLaunch=127.0.0.1:$port")
    }
    $base = @(('"{0}\DarkerRun.uproject"' -f $root), '/Game/Hideout/Maps/Hideout', '-game', '-NoSplash',
        '-Unattended', '-NoCrashDialog', '-notraceserver', ('-UserDir="{0}"' -f $runtime)) + $ddc
    $phases = switch ($Phase) {
        all { 'forge','multistory','prison','resume' }
        encounters { 'forge','multistory','prison','resume' }
        previews { 'preview-multistory','preview-prison' }
        automation { }
        default { $Phase }
    }
    Add-Type -AssemblyName System.Drawing
    foreach ($name in $phases) {
        $capture = Join-Path $run $name
        New-Item -ItemType Directory (Join-Path $capture 'frames') -Force | Out-Null
        $log = Join-Path $capture 'runtime.log'
        $scenarioProfile = if ($name.StartsWith('preview')) { "$id-$name" } else { $saveProfile }
        $gameArgs = @('-windowed','-ResX=1920','-ResY=1080','-ForceRes','-RenderOffscreen','-DarkerM4QA',
            "-M4Phase=$name", "-M4Profile=$scenarioProfile", ('-M4Output="{0}"' -f $capture),
            '-ExecCmds=DisableAllScreenMessages', ('-abslog="{0}"' -f $log))
        $attempt = Invoke-Unreal ($base + $gameArgs) $log
        $attempt.name = $name
        $contents = Get-Content -LiteralPath $log -Raw -Encoding UTF8
        $chosen = [regex]::Match($contents, 'LogD3D12RHI: Chosen D3D12 Adapter Id = (\d+)')
        $attempt.gpu5070 = $chosen.Success -and $contents -match ('LogD3D12RHI: Found D3D12 adapter ' +
            $chosen.Groups[1].Value + ': NVIDIA GeForce RTX 5070')
        $attempt.passed = $contents.Contains("M4 QA $name PASS:")
        $attempt.prohibited = @([regex]::Matches($contents, $prohibitedPattern) |
            ForEach-Object Value)
        $attempt.screenshots = @()
        foreach ($image in Get-ChildItem -LiteralPath $capture -Filter '*.png') {
            $bitmap = [Drawing.Bitmap]::new($image.FullName)
            try {
                $attempt.screenshots += @{file=$image.Name; width=$bitmap.Width; height=$bitmap.Height}
                if ($bitmap.Width -ne 1920 -or $bitmap.Height -ne 1080) {
                    $report.errors += "Incorrect capture size in $($image.Name)."
                }
            } finally { $bitmap.Dispose() }
        }
        if ($name -eq 'prison') {
            $attempt.missingScreenshots = @('04_prison_expedition.png','06_cave_troll_loot_and_extract.png' |
                Where-Object { -not (Test-Path -LiteralPath (Join-Path $capture $_) -PathType Leaf) })
        }
        if ($name -eq 'm6') {
            $attempt.missingScreenshots = @('m6_q_shield_hit.png' |
                Where-Object { -not (Test-Path -LiteralPath (Join-Path $capture $_) -PathType Leaf) })
        }
        $report.phases += $attempt
        if ($attempt.exitCode -or $attempt.residual -or -not $attempt.gpu5070 -or -not $attempt.passed -or
            $attempt.prohibited.Count -or $attempt.missingScreenshots.Count) {
            $report.errors += "$name failed. See $log."
            if ($Phase -in @('all','encounters')) { break }
            continue
        }
        if ($name.StartsWith('preview')) {
            $previews = Join-Path $out 'preview_sources'
            New-Item -ItemType Directory $previews -Force | Out-Null
            Get-ChildItem -LiteralPath $capture -Filter 'T_*.png' | Copy-Item -Destination $previews
        } else {
            Get-ChildItem -LiteralPath $capture -Filter '*.png' | Copy-Item -Destination $out
        }
        if ($name -eq 'prison') {
            $encode = Join-Path $PSScriptRoot 'encode_m3_combat_video.py'
            & python $encode (Join-Path $capture 'frames') $out --prefix cave_troll_boss --frame-seconds 0.066666667
            if ($LASTEXITCODE) { throw 'Boss video encoding failed.' }
        }
        if ($name -eq 'm6') {
            $encode = Join-Path $PSScriptRoot 'encode_m3_combat_video.py'
            & python $encode (Join-Path $capture 'frames') $capture --prefix m6_iron_skill --frame-seconds 0.033333333
            if ($LASTEXITCODE) { throw 'M6 skill video encoding failed.' }
        }
    }
    if ($Phase -in @('all','automation')) {
        $log = Join-Path $run 'automation.log'
        $result = Invoke-Unreal ($base + @('-nullrhi','-nosound','-DarkerTransientSave',
            '-ExecCmds="Automation RunTests DarkerRun"', '-TestExit="Automation Test Queue Empty"',
            ('-abslog="{0}"' -f $log))) $log
        $report.tests = @(Select-String -LiteralPath $log -Encoding UTF8 -Pattern 'Test Completed.*Result=.*DarkerRun\.' |
            ForEach-Object Line)
        $report.automation = $result
        $report.automation.prohibited = @([regex]::Matches((Get-Content -LiteralPath $log -Raw -Encoding UTF8), $prohibitedPattern) |
            ForEach-Object Value)
        $successes = @($report.tests -match 'LogAutomationController: Display: Test Completed.*Result=\{(?:Success|\u6210\u529F)\}')
        if ($result.exitCode -or $result.residual -or $report.tests.Count -lt 13 -or $successes.Count -ne $report.tests.Count -or $result.prohibited.Count) {
            $report.errors += "Expected at least 13 passing automation tests and a clean log. See $log."
        }
    }
    if ($Phase -eq 'all') {
        if ($zen -and -not $zen.HasExited) { $zen.Kill(); $zen.WaitForExit(10000) | Out-Null }
        & powershell.exe -NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot 'verify_m3.ps1')
        $report.regressions.M1_M2_M3 = @{exitCode=$LASTEXITCODE; report='QA/M3/report.json'}
        if ($LASTEXITCODE) { $report.errors += 'M1/M2/M3 live regression failed.' }
    }
} catch {
    $report.errors += $_.Exception.Message
} finally {
    if ($zen) {
        if (-not $zen.HasExited) { $zen.Kill() }
        if (-not $zen.WaitForExit(10000)) { $report.errors += 'Zen process stayed active.' }
        $zen.Dispose()
    }
    $report.passed = $report.errors.Count -eq 0
    $report.finishedUtc = [datetime]::UtcNow.ToString('o')
    if ($locked) {
        $report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $run 'report.json') -Encoding UTF8
        if ($Phase -eq 'all') { Copy-Item -LiteralPath (Join-Path $run 'report.json') -Destination $out -Force }
        $mutex.ReleaseMutex()
    }
    $mutex.Dispose()
}
Write-Output "M4 $Phase report: $run\report.json"
if (-not $report.passed) { $report.errors | Write-Output; exit 1 }
