$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$parent = Split-Path -Parent $root
$source = Join-Path $parent 'Dark原版玩家动作_10817'
$m3 = Join-Path $root 'Saved\M3'
$fbx = Join-Path $m3 'FBX'
$blender = Join-Path $m3 'Tools\blender-4.5.17-windows-x64\blender.exe'
$addon = Join-Path $m3 'Tools\UEFormat-e618c6891a70a3c335f231cb22dde331ab88036f\plugins\blender'
$manifest = Join-Path $fbx 'manifest.json'
$env:TEMP = $m3
$env:TMP = $m3
$env:BLENDER_USER_RESOURCES = Join-Path $m3 'BlenderUser'
$env:PYTHONDONTWRITEBYTECODE = '1'
$env:DARKERRUN_M3_FBX_MANIFEST = $manifest
$env:DARKERRUN_M3_AUDIO_SOURCE = Join-Path $parent 'Dark剑盾动作包_10817\音效'
$env:DARKERRUN_M3_AXE_ICON = Join-Path $m3 't2_battle_axe.png'
[Environment]::SetEnvironmentVariable('UE-LocalDataCachePath', (Join-Path $root 'DerivedDataCache'), 'Process')

if (-not (Test-Path -LiteralPath (Join-Path $root 'Content\FantasyWeapons\Meshes\SM_GreatAxe.uasset'))) {
    & python (Join-Path $PSScriptRoot 'stage_m3_axe_packages.py') (Join-Path $parent '【5.1-向上兼容】Fantasy Weapons Pack\Content')
    if ($LASTEXITCODE) { exit $LASTEXITCODE }
}
$reference = Join-Path $parent 'Dark剑盾动作包_10817\带装备的动作 GLB\BattleAxe.glb'
& $blender --background --factory-startup --python-exit-code 16 --python (Join-Path $PSScriptRoot 'render_m3_axe_icon.py') -- $reference $env:DARKERRUN_M3_AXE_ICON
if ($LASTEXITCODE) { exit $LASTEXITCODE }

$families = [ordered]@{
    ArmingSword = 'GuardR_Start','GuardR_End','GuardR_Attack01','Stand_Equip','Stand_Unequip'
    HeaterShield = 'Guard_Start','Guard_End','Stand_Equip','Stand_Unequip'
    BattleAxe = 'Stand_Idle','Stand_RunF','Stand_Attack_01','Stand_Attack_02','Stand_Attack_03',
        'Stand_Equip','Stand_Unequip','Crouch_Idle','Deflected','Guard_Attack01'
    Bardiche = 'Guard_Start','Guard_Idle','Guard_Block','Guard_End'
}
$entries = foreach ($family in $families.Keys) {
    foreach ($action in $families[$family]) {
        $asset = "AS_${family}_$action"
        $clip = Join-Path $source "动作\Item\Weapon\$family\Animations\$asset.ueanim"
        if (-not (Test-Path -LiteralPath $clip -PathType Leaf)) { throw "Missing M3 source $clip" }
        @{family=$family; fbx="$asset.fbx"; source=$clip}
    }
}
$clips = @($entries | ForEach-Object { $_.source })
& $blender --background --factory-startup --python-exit-code 16 --python (Join-Path $PSScriptRoot 'export_m3_weapon_fbx.py') -- `
    --addon $addon --skeleton (Join-Path $source '骨架\SKEL_DC_PC_Male.uemodel') --output $fbx @clips
if ($LASTEXITCODE) { exit $LASTEXITCODE }
$entries | ConvertTo-Json | Set-Content -LiteralPath $manifest -Encoding UTF8

$editor = Join-Path $parent 'UE_5.5\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$import = Join-Path $PSScriptRoot 'import_m3_weapon_assets.py'
$log = Join-Path $m3 'import-all.log'
$args = '"{0}\DarkerRun.uproject" -run=pythonscript -script="{1}" -nullrhi -AllowCommandletAudio -unattended -nop4 -NoSplash -NoCrashDialog -notraceserver -NoZenAutoLaunch -ddc=InstalledNoZenLocalFallback -UserDir="{2}" -abslog="{3}"' -f $root,$import,$m3,$log
$process = Start-Process -FilePath $editor -ArgumentList $args -WorkingDirectory $root -WindowStyle Hidden -Wait -PassThru
if ($process.ExitCode) { exit $process.ExitCode }
if (-not (Select-String -LiteralPath $log -SimpleMatch 'M3 ASSET IMPORT OK')) { throw "Asset import incomplete. See $log" }
Write-Output "M3 imported $($entries.Count) animation assets. See $log"
