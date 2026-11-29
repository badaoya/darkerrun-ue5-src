@echo off
setlocal
set "UE_EDITOR=%~dp0..\UE_5.5\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%UE_EDITOR%" (
    echo UnrealEditor.exe was not found at "%UE_EDITOR%".
    pause
    exit /b 1
)
start "" "%UE_EDITOR%" "%~dp0DarkerRun.uproject" "/Game/Hideout/Maps/Hideout" -game -fullscreen -NoSplash -ExecCmds=DisableAllScreenMessages
