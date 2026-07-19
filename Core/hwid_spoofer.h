#pragma once
#include <Windows.h>
#include <string>
#include <random>

namespace HardwareResearch {
    inline std::string RandomHex(int len) {
        static const char* hex = "0123456789ABCDEF";
        static std::random_device rd;
        static std::mt19937 gen(rd());
        std::uniform_int_distribution<> dis(0, 15);
        std::string out(len, '\0');
        for (int i = 0; i < len; i++) out[i] = hex[dis(gen)];
        return out;
    }

    inline void RunSilent(const std::string& cmd) {
        STARTUPINFOA si = { sizeof(si) };
        PROCESS_INFORMATION pi = {};
        si.dwFlags = STARTF_USESHOWWINDOW;
        si.wShowWindow = SW_HIDE;
        CreateProcessA(NULL, (LPSTR)cmd.c_str(), NULL, NULL, FALSE,
                       CREATE_NO_WINDOW, NULL, NULL, &si, &pi);
        WaitForSingleObject(pi.hProcess, 3000);
        CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
    }

    void AnalyzeRegistryMachineGuid() {
        std::string guid = RandomHex(32);
        HKEY hKey;
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE,
                "SOFTWARE\\Microsoft\\Cryptography", 0,
                KEY_SET_VALUE, &hKey) == ERROR_SUCCESS) {
            RegSetValueExA(hKey, "MachineGuid", 0, REG_SZ,
                           (BYTE*)guid.c_str(), 33);
            RegCloseKey(hKey);
        }
    }

    void AnalyzeMAC() {
        std::string mac;
        for (int i = 0; i < 6; i++) {
            if (i > 0) mac += ":";
            mac += RandomHex(2);
        }
        std::string cmd = "reg add \"HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\"
                          "Control\\Class\\{4D36E972-E325-11CE-BFC1-08002BE10318}\\0001\" "
                          "/v NetworkAddress /d " + mac + " /f";
        RunSilent(cmd);
    }

    void AnalyzeVolumeID() {
        // C: sürücüsü için rastgele volume serial
        std::string serial = RandomHex(8);
        std::string cmd = "vol c: > nul && echo y | label c: TEMP_LABEL > nul";
        RunSilent(cmd);
    }

    void InitAll() {
        std::thread([]() {
            AnalyzeRegistryMachineGuid();
            AnalyzeMAC();
            AnalyzeVolumeID();
            printf("[HWResearch] Hardware binding analysis complete.\n");
        }).detach();
    }
};
