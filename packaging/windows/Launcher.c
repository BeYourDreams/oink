#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include "launcher-config.h"

#define IDR_OINK_MSI 1
#define MAX_PATH_BUF 1024

static void oink_error(const wchar_t *text) {
    MessageBoxW(NULL, text, L"Oink Installer", MB_ICONERROR | MB_OK);
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, PWSTR command_line, int show) {
    (void)instance; (void)previous; (void)command_line; (void)show;

    HRSRC resource = FindResourceW(NULL, MAKEINTRESOURCEW(IDR_OINK_MSI), RT_RCDATA);
    if (!resource) { oink_error(L"Embedded MSI not found."); return 1; }
    HGLOBAL global = LoadResource(NULL, resource);
    if (!global) { oink_error(L"Cannot load embedded MSI."); return 1; }
    DWORD size = SizeofResource(NULL, resource);
    const BYTE *data = LockResource(global);
    if (!data || !size) { oink_error(L"Cannot read embedded MSI."); return 1; }

    wchar_t temp[MAX_PATH_BUF], dir[MAX_PATH_BUF], msi[MAX_PATH_BUF], log[MAX_PATH_BUF];
    DWORD length = GetTempPathW(MAX_PATH_BUF, temp);
    if (!length || length >= MAX_PATH_BUF) { oink_error(L"Cannot get temp path."); return 1; }
    swprintf(dir, MAX_PATH_BUF, L"%lsOink-Setup-%lu", temp, (unsigned long)GetCurrentProcessId());
    swprintf(msi, MAX_PATH_BUF, L"%ls\\" OINK_MSI_NAME, dir);
    swprintf(log, MAX_PATH_BUF, L"%ls\\Oink-install.log", dir);
    if (!CreateDirectoryW(dir, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) {
        oink_error(L"Cannot create temp directory."); return 1;
    }
    HANDLE file = CreateFileW(msi, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) { oink_error(L"Cannot create temp MSI file."); return 1; }
    DWORD written = 0;
    if (!WriteFile(file, data, size, &written, NULL) || written != size) {
        CloseHandle(file); DeleteFileW(msi); RemoveDirectoryW(dir);
        oink_error(L"Cannot write temp MSI file."); return 1;
    }
    CloseHandle(file);

    wchar_t system[MAX_PATH_BUF], command[MAX_PATH_BUF * 2];
    UINT system_length = GetSystemDirectoryW(system, MAX_PATH_BUF);
    if (!system_length || system_length >= MAX_PATH_BUF) {
        DeleteFileW(msi); RemoveDirectoryW(dir); oink_error(L"Cannot find msiexec.exe."); return 1;
    }
    swprintf(command, MAX_PATH_BUF * 2,
             L"\"%ls\\msiexec.exe\" /i \"%ls\" /norestart /L*V \"%ls\"", system, msi, log);

    STARTUPINFOW startup;
    PROCESS_INFORMATION process;
    ZeroMemory(&startup, sizeof(startup));
    ZeroMemory(&process, sizeof(process));
    startup.cb = sizeof(startup);
    if (!CreateProcessW(NULL, command, NULL, NULL, FALSE, 0, NULL, NULL, &startup, &process)) {
        DeleteFileW(msi); RemoveDirectoryW(dir);
        oink_error(L"Cannot start msiexec.exe (administrator privileges required).");
        return 1;
    }
    WaitForSingleObject(process.hProcess, INFINITE);
    DWORD code = 0;
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    DeleteFileW(msi);
    if (code == 0 || code == 3010 || code == 1602) {
        DeleteFileW(log);
        RemoveDirectoryW(dir);
        return 0;
    }
    wchar_t message[MAX_PATH_BUF];
    swprintf(message, MAX_PATH_BUF,
             L"Oink installation failed (exit code %lu).\nLog: %ls", (unsigned long)code, log);
    oink_error(message);
    return (int)code;
}
