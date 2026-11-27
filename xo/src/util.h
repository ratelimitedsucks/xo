// XO — small shared helpers: UTF-8/UTF-16, paths, child processes (never with a console window).
#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace xo
{
    std::wstring W(const std::string& utf8);
    std::string  U(const std::wstring& wide);
    std::string  Lower(std::string s);
    std::string  Trim(const std::string& s);
    std::vector<std::string> Split(const std::string& s, char sep);
    bool         StartsWithI(const std::string& s, const std::string& prefix);
    std::string  Fmt(const char* fmt, ...);

    // Paths
    std::wstring ExeDir();
    std::wstring ExePath();
    std::wstring ProgramDataDir();      // %ProgramData%\XO   (created on demand)
    std::wstring AppDataDir();          // %APPDATA%\XO       (created on demand)
    bool         EnsureDir(const std::wstring& dir);
    // True when the file/folder is owned by Administrators or SYSTEM (so a standard user cannot have planted
    // or still edit it). Used before an elevated XO acts on journals and backups.
    bool         TrustedOwner(const std::wstring& path);
    bool         FileExists(const std::wstring& path);
    bool         ReadFileBytes(const std::wstring& path, std::vector<uint8_t>& out);
    bool         WriteFileBytes(const std::wstring& path, const void* data, size_t size);
    bool         WriteFileText(const std::wstring& path, const std::string& utf8);
    std::string  NowStamp();            // 2026-11-24 03:14:07
    std::string  NowFileStamp();        // 20261124-031407

    // Process
    struct RunResult
    {
        bool        started = false;
        bool        timedOut = false;
        bool        cancelled = false;
        uint32_t    exitCode = 0xFFFFFFFF;
        std::string output;             // stdout + stderr, decoded (UTF-16LE or OEM/UTF-8)
    };
    // Runs `program args` hidden (CREATE_NO_WINDOW), captures output. cancel may be null.
    RunResult    Run(const std::wstring& program, const std::wstring& args, uint32_t timeoutMs = 120000,
                     const std::atomic<bool>* cancel = nullptr);
    RunResult    RunPowerShell(const std::string& script, uint32_t timeoutMs = 180000,
                               const std::atomic<bool>* cancel = nullptr);
    std::wstring SystemExe(const wchar_t* name);    // C:\Windows\System32\<name> (Sysnative-safe)

    // Security context
    bool         IsElevated();
    bool         RelaunchElevated(const std::wstring& extraArgs);   // ShellExecute "runas"; user-initiated only
}
