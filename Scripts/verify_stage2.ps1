param(
    [ValidateSet('all','automation','net','visual')]
    [string] $Phase = 'all',
    [ValidateRange(60, 1800)] [int] $TimeoutSeconds = 480
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$editor = Join-Path (Split-Path -Parent $root) 'UE_5.5\Engine\Binaries\Win64\UnrealEditor.exe'
$editorCmd = Join-Path (Split-Path -Parent $root) 'UE_5.5\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$id = 'stage2-' + [guid]::NewGuid().ToString('N').Substring(0, 12)
$out = Join-Path $root 'QA\Stage2'
$run = Join-Path $out $id
$runtime = Join-Path $root "Saved\Stage2\QAUser\$id"
$report = [ordered]@{
    passed=$false; run=$id; phase=$Phase; desktop=$env:DARKERRUN_QA_DESKTOP
    startedUtc=[DateTime]::UtcNow.ToString('o'); isolatedDesktopVerified=$false
    tests=@(); netProbe=$null; visual=$null; errors=@()
}
$mutex = [Threading.Mutex]::new($false, 'Local\DarkerRun-Stage2-QA')
$locked = $false
$zen = $null
$prohibited = '(?im)^.*(?:Fatal error|Ensure condition|Log\w+: Error:|Failed to (?:load|compile).*(?:Material|Texture)|SkipPackage:\s*/Game/Items/Icons\b|Default Material will be used).*$'

function Invoke-Unreal([string] $Exe, [string[]] $Arguments, [string] $Log) {
    $process = Start-Process -FilePath $Exe -WorkingDirectory $root -ArgumentList $Arguments -WindowStyle Hidden -PassThru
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
    if (-not $locked) { throw 'Another Stage2 QA run is active.' }
    New-Item -ItemType Directory -Path $run, $runtime -Force | Out-Null
    if (-not $env:DARKERRUN_QA_DESKTOP -or -not $env:DARKERRUN_QA_PYTHONW) {
        throw 'Launch with python Scripts/run_qa_background.py Scripts/verify_stage2.ps1.'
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
    if (Test-Path -LiteralPath (Join-Path $cache 'root_manifest')) {
        $listener = [Net.Sockets.TcpListener]::new([Net.IPAddress]::Loopback, 0)
        $listener.Start()
        try { $port = $listener.LocalEndpoint.Port } finally { $listener.Stop() }
        $zenArgs = '--port {0} --data-dir "{1}" --http asio --http-forceloopback --owner-pid {2} --quiet' -f $port, $cache, $PID
        $zen = Start-Process (Join-Path (Split-Path -Parent $editor) 'zenserver.exe') -WorkingDirectory $cache -ArgumentList $zenArgs -WindowStyle Hidden -PassThru
        for ($attempt=0; $attempt -lt 25 -and -not $zen.HasExited; ++$attempt) {
            try {
                if ((Invoke-WebRequest -UseBasicParsing "http://127.0.0.1:$port/health/ready" -TimeoutSec 1).StatusCode -eq 200) {
                    $ddc = @("-NoZenAutoLaunch=127.0.0.1:$port")
                    break
                }
            } catch { Start-Sleep -Milliseconds 200 }
        }
    }

    $base = @(('"{0}\DarkerRun.uproject"' -f $root), '/Game/Hideout/Maps/Hideout', '-game',
        '-NoSplash', '-Unattended', '-NoCrashDialog', '-notraceserver', ('-UserDir="{0}"' -f $runtime)) + $ddc

    if ($Phase -in @('all','automation')) {
        $log = Join-Path $run 'automation.log'
        $automation = Invoke-Unreal $editor ($base + @('-NullRHI','-NoSound','-DarkerTransientSave',
            '-ExecCmds="Automation RunTests DarkerRun."','-TestExit="Automation Test Queue Empty"',
            ('-abslog="{0}"' -f $log))) $log
        $report.tests = @($automation.text -split "\r?\n" | Where-Object { $_ -match 'Test Completed.*DarkerRun\.' })
        $successes = @($report.tests | Where-Object { $_ -match 'Result=\{(?:Success|\u6210\u529F)\}' })
        $automation.Remove('text')
        $report.automation = $automation
        if ($automation.exitCode -or $automation.prohibited.Count -or $report.tests.Count -lt 20 -or $successes.Count -ne $report.tests.Count) {
            $report.errors += "Expected at least 20 passing automation tests and a clean log (got $($successes.Count)/$($report.tests.Count)). See $log"
        }
    }

    if ($Phase -in @('all','net')) {
        $netDir = Join-Path $run 'net'
        New-Item -ItemType Directory -Path $netDir -Force | Out-Null
        $netPort = 17777 + (Get-Random -Minimum 0 -Maximum 800)
        $srvLog = Join-Path $netDir 'server.log'
        $aLog = Join-Path $netDir 'clientA.log'
        $bLog = Join-Path $netDir 'clientB.log'
        $uproj = '"{0}\DarkerRun.uproject"' -f $root
        $common = @('-NoSplash', '-Unattended', '-NoCrashDialog', '-notraceserver', '-NullRHI', '-NoSound', '-DarkerTransientSave') + $ddc

        $srvArgs = @($uproj, '/Game/DepthsBelow/Maps/Map_Main', '-server', "-port=$netPort",
            ('-UserDir="{0}\srv"' -f $runtime), ('-abslog="{0}"' -f $srvLog)) + $common
        $aArgs = @($uproj, "127.0.0.1:$netPort", '-game', '-Stage2NetProbe=clientA',
            ('-UserDir="{0}\clientA"' -f $runtime), ('-abslog="{0}"' -f $aLog)) + $common
        $bArgs = @($uproj, "127.0.0.1:$netPort", '-game', '-Stage2NetProbe=clientB',
            ('-UserDir="{0}\clientB"' -f $runtime), ('-abslog="{0}"' -f $bLog)) + $common

        Write-Output "Stage2 Dedicated Server + 2 Clients net probe on port $netPort"
        $srvProc = Start-Process -FilePath $editorCmd -WorkingDirectory $root -ArgumentList $srvArgs -WindowStyle Hidden -PassThru
        $aProc = $null; $bProc = $null
        try {
            $srvReady = $false
            for ($i = 0; $i -lt 120 -and -not $srvProc.HasExited; ++$i) {
                Start-Sleep -Milliseconds 500
                if (Test-Path -LiteralPath $srvLog) {
                    $srvTxt = Get-Content -LiteralPath $srvLog -Raw -Encoding UTF8 -ErrorAction SilentlyContinue
                    if ($srvTxt -match 'Stage2 benchmark segment ready') { $srvReady = $true; break }
                }
            }
            if (-not $srvReady) { throw "Dedicated server did not become ready. See $srvLog" }

            $aProc = Start-Process -FilePath $editor -WorkingDirectory $root -ArgumentList $aArgs -WindowStyle Hidden -PassThru
            Start-Sleep -Milliseconds 1200
            $bProc = Start-Process -FilePath $editor -WorkingDirectory $root -ArgumentList $bArgs -WindowStyle Hidden -PassThru

            $aDone = $aProc.WaitForExit(1000 * 90)
            $bDone = $bProc.WaitForExit(1000 * 90)
            $aCode = if ($aDone) { $aProc.ExitCode } else { 124 }
            $bCode = if ($bDone) { $bProc.ExitCode } else { 124 }
        } finally {
            foreach ($p in @($aProc, $bProc, $srvProc)) {
                if ($p -and -not $p.HasExited) { $p.Kill(); $p.WaitForExit(5000) | Out-Null }
                if ($p) { $p.Dispose() }
            }
        }
        $srvText = if (Test-Path -LiteralPath $srvLog) { Get-Content -LiteralPath $srvLog -Raw -Encoding UTF8 } else { '' }
        $aText = if (Test-Path -LiteralPath $aLog) { Get-Content -LiteralPath $aLog -Raw -Encoding UTF8 } else { '' }
        $bText = if (Test-Path -LiteralPath $bLog) { Get-Content -LiteralPath $bLog -Raw -Encoding UTF8 } else { '' }
        $srvBad = @([regex]::Matches($srvText, $prohibited) | ForEach-Object Value)
        $aBad = @([regex]::Matches($aText, $prohibited) | ForEach-Object Value)
        $bBad = @([regex]::Matches($bText, $prohibited) | ForEach-Object Value)
        $netPassed = ($aCode -eq 0 -and $bCode -eq 0 -and $srvBad.Count -eq 0 -and $aBad.Count -eq 0 -and $bBad.Count -eq 0 -and
            $aText.Contains('Stage2 NetProbe clientA PASS:') -and $bText.Contains('Stage2 NetProbe clientB PASS:'))
        $report.netProbe = [ordered]@{
            passed=$netPassed; port=$netPort; clientAExit=$aCode; clientBExit=$bCode
            serverLog=$srvLog; clientALog=$aLog; clientBLog=$bLog
            prohibitedCount=($srvBad.Count + $aBad.Count + $bBad.Count)
            clientAPass=$aText.Contains('Stage2 NetProbe clientA PASS:')
            clientBPass=$bText.Contains('Stage2 NetProbe clientB PASS:')
        }
        if (-not $netPassed) {
            $report.errors += "Dedicated Server + 2 Clients net probe failed. See $netDir"
        }
    }

    if ($Phase -in @('all','visual')) {
        Add-Type -AssemblyName System.Drawing
        $visDir = Join-Path $run 'visual'
        New-Item -ItemType Directory -Path (Join-Path $visDir 'frames') -Force | Out-Null
        $log = Join-Path $visDir 'runtime.log'
        $args = @('-dx12', '-windowed', '-ResX=1920', '-ResY=1080', '-ForceRes', '-RenderOffscreen', '-NoSound',
            '-ExecCmds=DisableAllScreenMessages', '-DarkerTransientSave', '-DarkerStage2QA',
            ('-Stage2Output="{0}"' -f $visDir), ('-abslog="{0}"' -f $log))
        Write-Output "Stage2 visual RTX 5070 benchmark on $id"
        $result = Invoke-Unreal $editor ($base + $args) $log
        $expected = @(
            '01_dungeon_entrance_still.png',
            '02_door_interact_open.png',
            '03_combat_windup_and_guard.png',
            '04_combat_hit_and_feedback.png',
            '05_room_chest_search_loot.png',
            '06_hideout_camp_and_fortification.png'
        )
        $shots = @()
        $visPassed = ($result.exitCode -eq 0 -and $result.gpu5070 -and $result.prohibited.Count -eq 0 -and
            $result.text.Contains('Stage2 QA PASS:'))
        foreach ($name in $expected) {
            $file = Join-Path $visDir $name
            if (-not (Test-Path -LiteralPath $file)) { $visPassed = $false; continue }
            $img = [Drawing.Image]::FromFile($file)
            try { $w = $img.Width; $h = $img.Height } finally { $img.Dispose() }
            $shots += [ordered]@{ file=$file; width=$w; height=$h }
            if ($w -ne 1920 -or $h -ne 1080) { $visPassed = $false }
            Copy-Item -LiteralPath $file -Destination (Join-Path $out $name) -Force
        }
        $result.Remove('text')
        $result.passed = $visPassed
        $result.screenshots = $shots

        $framesDir = Join-Path $visDir 'frames'
        $frameCount = (Get-ChildItem -LiteralPath $framesDir -Filter 'frame_*.png' -ErrorAction SilentlyContinue | Measure-Object).Count
        $video = Join-Path $out 'stage2_combat_real_time.mp4'
        if ($frameCount -ge 30) {
            & python (Join-Path $PSScriptRoot 'encode_m3_combat_video.py') $framesDir $out --prefix stage2_combat --frame-seconds 0.05 | Out-Null
            if ($LASTEXITCODE -eq 0 -and (Test-Path -LiteralPath $video)) {
                $result.video = $video
                $result.frameCount = $frameCount
            }
        }
        $report.visual = $result
        if (-not $visPassed) { $report.errors += "Stage2 visual GPU benchmark failed. See $log" }
    }

    $report.passed = ($report.errors.Count -eq 0)
    $report.finishedUtc = [DateTime]::UtcNow.ToString('o')
    $json = $report | ConvertTo-Json -Depth 6
    Set-Content -LiteralPath (Join-Path $run 'report.json') -Value $json -Encoding UTF8
    Set-Content -LiteralPath (Join-Path $out 'report.json') -Value $json -Encoding UTF8
    if (-not $report.passed) { throw ($report.errors -join '; ') }
    Write-Output "Stage2 QA PASSED: $run"
} finally {
    if ($zen -and -not $zen.HasExited) { $zen.Kill(); $zen.WaitForExit(5000) | Out-Null }
    if ($zen) { $zen.Dispose() }
    if ($locked) { $mutex.ReleaseMutex() }
    $mutex.Dispose()
}
