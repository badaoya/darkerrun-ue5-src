"""Run a PowerShell QA script on a private Windows desktop (requires pywin32)."""

import os
from pathlib import Path
import shutil
import subprocess
import sys
import uuid

import win32api
import win32con
import win32event
import win32job
import win32process
import win32service


PREFIX = "DarkerRun-QA-"


def current_desktop():
    handle = win32service.GetThreadDesktop(win32api.GetCurrentThreadId())
    try:
        return win32service.GetUserObjectInformation(handle, win32service.UOI_NAME)
    finally:
        handle.Detach()  # GetThreadDesktop returns a borrowed handle.


def run_on(desktop, command, environment):
    startup = win32process.STARTUPINFO()
    startup.lpDesktop = "WinSta0\\" + desktop
    job = win32job.CreateJobObject(None, "")
    try:
        limits_class = win32job.JobObjectExtendedLimitInformation
        limits = win32job.QueryInformationJobObject(job, limits_class)
        limits["BasicLimitInformation"]["LimitFlags"] |= win32job.JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE
        win32job.SetInformationJobObject(job, limits_class, limits)
        process, thread, _, _ = win32process.CreateProcess(
            command[0], subprocess.list2cmdline(command), None, None, False,
            win32con.CREATE_NO_WINDOW | win32con.CREATE_SUSPENDED,
            environment, os.getcwd(), startup,
        )
        try:
            try:
                win32job.AssignProcessToJobObject(job, process)
            except BaseException:
                win32api.TerminateProcess(process, 1)
                raise
            win32process.ResumeThread(thread)
            while win32event.WaitForSingleObject(process, 250) == win32event.WAIT_TIMEOUT:
                pass
            return win32process.GetExitCodeProcess(process)
        finally:
            thread.Close()
            process.Close()
    finally:
        job.Close()


def main(args):
    if len(args) == 2 and args[0] == "--check-desktop":
        return 0 if args[1].startswith(PREFIX) and current_desktop() == args[1] else 1
    if not args:
        raise SystemExit("Usage: python Scripts/run_qa_background.py path/to/test.ps1 [arguments]")

    script = Path(args[0]).resolve(strict=True)
    shell = shutil.which("powershell.exe")
    if not shell:
        raise SystemExit("Windows PowerShell (powershell.exe) is required.")
    desktop = PREFIX + uuid.uuid4().hex[:12]
    command = [shell, "-NoLogo", "-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass",
               "-File", str(script), *args[1:]]
    environment = os.environ.copy()
    environment["DARKERRUN_QA_DESKTOP"] = desktop
    environment["DARKERRUN_QA_PYTHONW"] = str(Path(sys.executable).with_name("pythonw.exe"))
    handle = win32service.CreateDesktop(desktop, 0, win32con.GENERIC_ALL, None)
    try:
        print(f"Running {script.name} on isolated desktop {desktop}", flush=True)
        exit_code = run_on(desktop, command, environment)
    finally:
        handle.CloseDesktop()
    print(f"{script.name} exited with code {exit_code}", flush=True)
    return exit_code


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
