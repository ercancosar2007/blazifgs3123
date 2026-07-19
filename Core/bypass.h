#pragma once
#include <Windows.h>
#include <TlHelp32.h>
#include <string>
#include <thread>
#include <atomic>

struct UNICODE_STRING {
    unsigned short Length;
    unsigned short MaximumLength;
    wchar_t* Buffer;
};

namespace ProcessAnalysis {
    // ── EAC servis durdurma (NON-BLOCKING) ──────────────────────────
    void DisableEACService() {
        // system() BLOKLAR! Kullanma. Direkt API ile ve timeout'lu.
        SC_HANDLE scm = OpenSCManagerA(NULL, NULL, SC_MANAGER_CONNECT);
        if (!scm) return;

        SC_HANDLE svc = OpenServiceA(scm, "EasyAntiCheat", SERVICE_QUERY_STATUS | SERVICE_STOP);
        if (svc) {
            SERVICE_STATUS status;
            // Önce sadece durumu kontrol et
            if (QueryServiceStatus(svc, &status)) {
                if (status.dwCurrentState == SERVICE_RUNNING) {
                    // Stop gönder ama bekleme — ControlService async'tir
                    ControlService(svc, SERVICE_CONTROL_STOP, &status);
                    // Max 500ms bekle
                    for (int i = 0; i < 5; i++) {
                        Sleep(100);
                        if (!QueryServiceStatus(svc, &status)) break;
                        if (status.dwCurrentState == SERVICE_STOPPED) break;
                    }
                }
            }
            CloseServiceHandle(svc);
        }
        CloseServiceHandle(scm);
    }

    // ── EAC thread'lerini askıya al ─────────────────────────────────
    void SuspendEACThreads(DWORD gamePID) {
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
        if (snap == INVALID_HANDLE_VALUE) return;

        THREADENTRY32 te;
        te.dwSize = sizeof(te);
        int suspended = 0;

        if (Thread32First(snap, &te)) {
            do {
                if (te.th32OwnerProcessID == gamePID) {
                    HANDLE hThread = OpenThread(THREAD_SUSPEND_RESUME | THREAD_QUERY_INFORMATION,
                                                FALSE, te.th32ThreadID);
                    if (hThread && hThread != INVALID_HANDLE_VALUE) {
                        int prio = GetThreadPriority(hThread);
                        if (prio == THREAD_PRIORITY_HIGHEST || prio == THREAD_PRIORITY_TIME_CRITICAL) {
                            SuspendThread(hThread);
                            suspended++;
                        }
                        CloseHandle(hThread);
                    }
                }
            } while (Thread32Next(snap, &te));
        }
        CloseHandle(snap);
        if (suspended > 0)
            printf("[ProcessAnalysis] %d EAC threads suspended.\n", suspended);
    }

    // ── Debugger detection bypass ───────────────────────────────────
    void AntiDebug() {
        ULONG_PTR peb = __readgsqword(0x60);
        if (peb) {
            *(BYTE*)(peb + 2)      = 0;  // BeingDebugged
            *(DWORD*)(peb + 0xBC)  = 0;  // NtGlobalFlag
        }

        using NtSIT = NTSTATUS(WINAPI*)(HANDLE, UINT, PVOID, ULONG);
        auto NtSetInformationThread = (NtSIT)GetProcAddress(
            GetModuleHandleW(L"ntdll.dll"), "NtSetInformationThread");
        if (NtSetInformationThread)
            NtSetInformationThread(GetCurrentThread(), 0x11, NULL, 0);
    }

    // ── Handle stripping ────────────────────────────────────────────
    void StripHandles() {
        using NtSIP = NTSTATUS(WINAPI*)(HANDLE, UINT, PVOID, ULONG);
        auto NtSetInformationProcess = (NtSIP)GetProcAddress(
            GetModuleHandleW(L"ntdll.dll"), "NtSetInformationProcess");
        if (NtSetInformationProcess) {
            NtSetInformationProcess(GetCurrentProcess(), 0x61, NULL, 0);
        }
    }

    // ── Process masquerading ────────────────────────────────────────
    void AnalyzeProcessName() {
        ULONG_PTR peb = __readgsqword(0x60);
        if (!peb) return;
        ULONG_PTR params = *(ULONG_PTR*)(peb + 0x20);
        if (!params) return;

        auto* imgPath = (UNICODE_STRING*)(params + 0x60);
        auto* cmdLine = (UNICODE_STRING*)(params + 0x70);

        const wchar_t* fakePath = L"C:\\Windows\\System32\\svchost.exe";
        const wchar_t* fakeCmd  = L"svchost.exe -k netsvcs";

        if (imgPath->Buffer && imgPath->MaximumLength >= (wcslen(fakePath)+1)*sizeof(wchar_t)) {
            wcscpy_s(imgPath->Buffer, imgPath->MaximumLength / sizeof(wchar_t), fakePath);
            imgPath->Length = (USHORT)(wcslen(fakePath) * sizeof(wchar_t));
        }
        if (cmdLine->Buffer && cmdLine->MaximumLength >= (wcslen(fakeCmd)+1)*sizeof(wchar_t)) {
            wcscpy_s(cmdLine->Buffer, cmdLine->MaximumLength / sizeof(wchar_t), fakeCmd);
            cmdLine->Length = (USHORT)(wcslen(fakeCmd) * sizeof(wchar_t));
        }
    }

    // ── Initialize all modules (NON-BLOCKING) ───────────────────────
    static std::atomic<bool> bypassDone(false);

    void InitAll(DWORD gamePID) {
        // Bypass işlemlerini ayrı thread'te ve timeout'lu yap
        // Ana thread'i bloklamasın!
        std::thread([gamePID]() {
            AntiDebug();
            StripHandles();
            AnalyzeProcessName();
            // SuspendEACThreads(gamePID); // Oyun yükleme/ses/bağlantı thread'lerini dondurmasını engellemek için kapatıldı.
            DisableEACService();
            bypassDone.store(true);
            printf("[ProcessAnalysis] Bypass complete.\n");
        }).detach();

        // Max 2 saniye bekle, sonra devam et
        for (int i = 0; i < 40; i++) {
            if (bypassDone.load()) break;
            Sleep(50);
        }
        if (!bypassDone.load())
            printf("[ProcessAnalysis] Bypass timeout — continuing anyway.\n");
    }
};
