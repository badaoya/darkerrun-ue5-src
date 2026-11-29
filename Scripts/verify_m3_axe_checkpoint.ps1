param([ValidateRange(30, 1200)] [int] $TimeoutSeconds = 300)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$editor = Join-Path (Split-Path -Parent $root) 'UE_5.5\Engine\Binaries\Win64\UnrealEditor.exe'
$id = 'axe-' + [guid]::NewGuid().ToString('N').Substring(0, 12)
$output = Join-Path $root "QA\M3\Checkpoint\$id"
$runtimeUser = Join-Path $root "Saved\M3\QAUser\$id"
$desktop = $env:DARKERRUN_QA_DESKTOP
if (-not $desktop -or -not $env:DARKERRUN_QA_PYTHONW) {
    throw 'Run via python Scripts/run_qa_background.py Scripts/verify_m3_axe_checkpoint.ps1.'
}
$probe = Start-Process -FilePath $env:DARKERRUN_QA_PYTHONW -WindowStyle Hidden -Wait -PassThru `
    -ArgumentList ('"{0}" --check-desktop {1}' -f (Join-Path $PSScriptRoot 'run_qa_background.py'), $desktop)
if ($probe.ExitCode -ne 0) { throw 'Process did not inherit the isolated desktop.' }
$probe.Dispose()
New-Item -ItemType Directory -Path $output, $runtimeUser -Force | Out-Null
$env:TEMP = $runtimeUser
$env:TMP = $runtimeUser
[Environment]::SetEnvironmentVariable('UE-LocalDataCachePath', (Join-Path $root 'DerivedDataCache'), 'Process')
$log = Join-Path $output 'runtime.log'
$launch = @(
    ('"{0}"' -f (Join-Path $root 'DarkerRun.uproject')), '/Game/DepthsBelow/Maps/Map_Main?game=/Script/VillagePlayer.VillageGameMode',
    '-game', '-windowed', '-ResX=1920', '-ResY=1080', '-ForceRes', '-RenderOffscreen', '-NoSplash', '-Unattended', '-NoCrashDialog',
    '-ExecCmds=DisableAllScreenMessages', '-notraceserver', '-DarkerTransientSave',
    ('-UserDir="{0}"' -f $runtimeUser), ('-abslog="{0}"' -f $log), ('-SwordReel="{0}"' -f $output), '-SwingAudit=m3-axe-sample'
)
$zen = $null
$game = $null
try {
    $cache = Join-Path $root 'Saved\M1\ZenCache'
    if (Test-Path -LiteralPath (Join-Path $cache 'root_manifest')) {
        $listener = [Net.Sockets.TcpListener]::new([Net.IPAddress]::Loopback, 0)
        $listener.Start()
        try { $port = $listener.LocalEndpoint.Port } finally { $listener.Stop() }
        $zen = Start-Process -FilePath (Join-Path (Split-Path -Parent $editor) 'zenserver.exe') `
            -ArgumentList ('--port {0} --data-dir "{1}" --http asio --http-forceloopback --owner-pid {2} --quiet' -f $port, $cache, $PID) `
            -WorkingDirectory $cache -WindowStyle Hidden -PassThru
        $ready = $false
        for ($attempt = 0; $attempt -lt 25 -and -not $zen.HasExited; $attempt++) {
            try {
                $ready = (Invoke-WebRequest -UseBasicParsing "http://127.0.0.1:$port/health/ready" -TimeoutSec 1).StatusCode -eq 200
                if ($ready) { break }
            } catch { Start-Sleep -Milliseconds 200 }
        }
        if (-not $ready) { throw 'Project-local Zen cache did not start.' }
        $launch += "-NoZenAutoLaunch=127.0.0.1:$port"
    } else { $launch += @('-NoZenAutoLaunch', '-ddc=InstalledNoZenLocalFallback') }
    $game = Start-Process -FilePath $editor -WorkingDirectory $root -WindowStyle Hidden -ArgumentList $launch -PassThru
    if (-not $game.WaitForExit($TimeoutSeconds * 1000)) { throw 'Axe checkpoint timed out.' }
    if ($game.ExitCode -ne 0) { throw "Unreal returned $($game.ExitCode). See $log" }
    $runtime = Get-Content -LiteralPath $log -Encoding UTF8 -Raw
    if ($runtime -match '(?i)Fatal error|ensure condition|skeleton mismatch' -or
        $runtime -notmatch 'M3 axe sample \| .* \| 1\.8\d\d \| speed [1-9]' -or
        -not (Get-ChildItem -LiteralPath $output -Filter 'fp_*.png') -or
        -not (Get-ChildItem -LiteralPath $output -Filter 'tp_*.png')) {
        throw "Axe checkpoint did not provide the required capture and motion evidence. See $log"
    }
    Write-Output "Axe checkpoint capture ready for grip review at $output"
} finally {
    foreach ($child in @($game, $zen)) {
        if ($null -eq $child) { continue }
        if (-not $child.HasExited) { $child.Kill() }
        $child.WaitForExit(10000) | Out-Null
        $child.Dispose()
    }
}
