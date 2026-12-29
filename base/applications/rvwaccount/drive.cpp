/*
 * PROJECT:     RVW OS account
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Google Drive as a disk of This Computer, with rclone and WinFsp
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

#include "account.h"
#include "client.h"

#define RUN_KEY     L"Software\\Microsoft\\Windows\\CurrentVersion\\Run"
#define RUN_NAME    L"RVW OS Drive"
#define DRIVE_KEY   L"Software\\RVW OS\\Account\\Drive"
#define STOP_EVENT  L"Local\\RVW OS Drive Stop"
#define MOUNT_MUTEX L"Local\\RVW OS Drive Mount"

static std::wstring
Expand(PCWSTR Path)
{
    WCHAR Value[MAX_PATH];

    return ExpandEnvironmentStringsW(Path, Value, ARRAYSIZE(Value)) ? Value : L"";
}

static std::wstring
DriveFolder()
{
    const std::wstring Path = Expand(L"%LOCALAPPDATA%\\RVW OS\\Drive");

    SHCreateDirectoryExW(NULL, Path.c_str(), NULL);
    return Path;
}

/* Runs a program without a window and ends it, with all it started, when Stop is set */
static bool
RunHidden(std::wstring Command, HANDLE Stop, DWORD &ExitCode)
{
    STARTUPINFOW Startup = { sizeof(Startup) };
    PROCESS_INFORMATION Process;
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION Limit = {};
    const HANDLE Job = CreateJobObjectW(NULL, NULL);
    bool Ended = false;

    ExitCode = ERROR_CANCELLED;
    Limit.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    SetInformationJobObject(Job, JobObjectExtendedLimitInformation, &Limit, sizeof(Limit));
    if (CreateProcessW(NULL, &Command[0], NULL, NULL, FALSE, CREATE_NO_WINDOW | CREATE_SUSPENDED, NULL, NULL, &Startup, &Process))
    {
        const HANDLE Handles[] = { Process.hProcess, Stop };

        AssignProcessToJobObject(Job, Process.hProcess);
        ResumeThread(Process.hThread);
        if (WaitForMultipleObjects(2, Handles, FALSE, INFINITE) == WAIT_OBJECT_0)
            Ended = GetExitCodeProcess(Process.hProcess, &ExitCode);
        else
        {
            /* Its files can only be deleted once it is gone */
            TerminateJobObject(Job, ERROR_CANCELLED);
            WaitForSingleObject(Process.hProcess, 10000);
        }
        CloseHandle(Process.hThread);
        CloseHandle(Process.hProcess);
    }
    CloseHandle(Job);
    return Ended;
}

static std::wstring
Rclone(PCWSTR Arguments)
{
    const std::wstring Path = DriveFolder();

    return L"\"" + Expand(L"%SystemRoot%\\CloudDrive\\rclone.exe") + L"\" " + Arguments + L" --config \"" + Path +
           L"\\rclone.conf\" --log-level NOTICE --log-file \"" + Path + L"\\drive.log\"";
}

static bool
HasFileSystem()
{
    WCHAR Path[MAX_PATH];
    DWORD Size = sizeof(Path);

    return RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\WinFsp", L"InstallDir", RRF_RT_REG_SZ | RRF_SUBKEY_WOW6432KEY, NULL,
                        Path, &Size) == ERROR_SUCCESS && PathIsDirectoryW(Path);
}

bool
IsDriveAvailable()
{
    return PathFileExistsW(Expand(L"%SystemRoot%\\CloudDrive\\rclone.exe").c_str());
}

bool
IsDriveConnected()
{
    WCHAR Value[8];
    DWORD Size = sizeof(Value);

    return RegGetValueW(HKEY_CURRENT_USER, DRIVE_KEY, L"Letter", RRF_RT_REG_SZ, NULL, Value, &Size) == ERROR_SUCCESS;
}

/* The disk keeps its letter; the first time it is G:, or the next one that is free */
static WCHAR
Letter()
{
    WCHAR Value[8] = L"";
    DWORD Size = sizeof(Value);
    const DWORD Used = GetLogicalDrives();

    RegGetValueW(HKEY_CURRENT_USER, DRIVE_KEY, L"Letter", RRF_RT_REG_SZ, NULL, Value, &Size);
    for (WCHAR Try = Value[0] >= L'D' && Value[0] <= L'Z' ? Value[0] : L'G'; Try <= L'Z'; Try++)
    {
        if (!(Used & (1u << (Try - L'A'))))
            return Try;
    }
    return 0;
}

static std::wstring
Program()
{
    WCHAR Path[MAX_PATH];

    GetModuleFileNameW(NULL, Path, ARRAYSIZE(Path));
    return Path;
}

/* Keeps the disk there until the user disconnects it. At sign-in the network may still be on its way, so it tries again */
int
MountDrive()
{
    const HANDLE Mutex = CreateMutexW(NULL, FALSE, MOUNT_MUTEX);
    const HANDLE Stop = CreateEventW(NULL, TRUE, FALSE, STOP_EVENT);
    DWORD Pause = 5000;

    if (!Mutex || !Stop || WaitForSingleObject(Mutex, 0) == WAIT_TIMEOUT)
        return 1;
    ResetEvent(Stop);
    do
    {
        const WCHAR Drive[] = { Letter(), L':', UNICODE_NULL };
        const ULONGLONG Start = GetTickCount64();
        DWORD ExitCode;

        if (!Drive[0])
            break;
        RegSetKeyValueW(HKEY_CURRENT_USER, DRIVE_KEY, L"Letter", REG_SZ, Drive, sizeof(Drive));
        if (!RunHidden(Rclone((std::wstring(L"mount GoogleDrive: ") + Drive + L" --volname \"Google Drive\" --no-console "
                               L"--vfs-cache-mode full --vfs-cache-max-size 5G --dir-cache-time 1h --poll-interval 30s "
                               L"--drive-skip-dangling-shortcuts --cache-dir \"" + DriveFolder() + L"\\cache\"").c_str()),
                       Stop, ExitCode))
        {
            break;
        }
        Pause = GetTickCount64() - Start > 60000 ? 5000 : std::min(Pause * 2, (DWORD)300000);
    } while (WaitForSingleObject(Stop, Pause) == WAIT_TIMEOUT);
    ReleaseMutex(Mutex);
    return 0;
}

static bool
WaitForDrive(HANDLE Cancel)
{
    for (UINT Try = 0; Try < 60; Try++)
    {
        WCHAR Value[8];
        DWORD Size = sizeof(Value);

        if (RegGetValueW(HKEY_CURRENT_USER, DRIVE_KEY, L"Letter", RRF_RT_REG_SZ, NULL, Value, &Size) == ERROR_SUCCESS &&
            GetDriveTypeW((std::wstring(Value) + L"\\").c_str()) > DRIVE_NO_ROOT_DIR)
        {
            return true;
        }
        if (WaitForSingleObject(Cancel, 1000) == WAIT_OBJECT_0)
            break;
    }
    return false;
}

bool
ConnectDrive(HANDLE Cancel)
{
    const std::wstring Command = L"\"" + Program() + L"\" /drive";
    DWORD ExitCode;

    if (!HasFileSystem())
    {
        RunHidden(L"msiexec.exe /i \"" + Expand(L"%SystemRoot%\\CloudDrive\\winfsp.msi") + L"\" /qn /norestart", Cancel, ExitCode);
        if (!HasFileSystem())
            return false;
    }
    /* The browser opens on the page of Google, where the user lets RVW OS see the files. The client that rclone brings is
     * shared by everyone who uses it, and Google blocks new sign-ins when there are too many */
    if (!RunHidden(Rclone((L"config create GoogleDrive drive scope=drive client_id=" GOOGLE_CLIENT_ID " client_secret="
                           GOOGLE_CLIENT_SECRET " config_is_local=true \"config_template_file=" +
                           Expand(L"%SystemRoot%\\CloudDrive\\drive.html") + L"\"").c_str()), Cancel, ExitCode) || ExitCode)
        return false;
    ShellExecuteW(NULL, NULL, Program().c_str(), L"/drive", NULL, SW_HIDE);
    if (!WaitForDrive(Cancel))
    {
        DisconnectDrive();
        return false;
    }
    RegSetKeyValueW(HKEY_CURRENT_USER, RUN_KEY, RUN_NAME, REG_SZ, Command.c_str(), (DWORD)((Command.size() + 1) * sizeof(WCHAR)));
    return true;
}

void
OpenDrive()
{
    WCHAR Value[8] = L"";
    DWORD Size = sizeof(Value);

    if (RegGetValueW(HKEY_CURRENT_USER, DRIVE_KEY, L"Letter", RRF_RT_REG_SZ, NULL, Value, &Size) == ERROR_SUCCESS)
        ShellExecuteW(NULL, L"open", (std::wstring(Value) + L"\\").c_str(), NULL, NULL, SW_SHOWNORMAL);
}

void
DisconnectDrive()
{
    const HANDLE Stop = OpenEventW(EVENT_MODIFY_STATE, FALSE, STOP_EVENT);
    const std::wstring Path = DriveFolder();

    if (Stop)
    {
        SetEvent(Stop);
        CloseHandle(Stop);
        const HANDLE Mutex = OpenMutexW(SYNCHRONIZE | MUTEX_MODIFY_STATE, FALSE, MOUNT_MUTEX);
        if (Mutex)
        {
            if (WaitForSingleObject(Mutex, 10000) != WAIT_TIMEOUT)
                ReleaseMutex(Mutex);
            CloseHandle(Mutex);
        }
    }
    RegDeleteKeyValueW(HKEY_CURRENT_USER, RUN_KEY, RUN_NAME);
    RegDeleteTreeW(HKEY_CURRENT_USER, DRIVE_KEY);
    /* The key to the files and the copies of them leave with it */
    if (Path.size() > 12)
    {
        std::wstring From = Path;
        SHFILEOPSTRUCTW Operation = { NULL, FO_DELETE, NULL, NULL, FOF_NO_UI };

        From.push_back(UNICODE_NULL);
        Operation.pFrom = From.c_str();
        for (UINT Try = 0; Try < 10 && PathFileExistsW(Path.c_str()); Try++)
        {
            DeleteFileW((Path + L"\\rclone.conf").c_str());
            if (SHFileOperationW(&Operation))
                Sleep(500);
        }
    }
}
