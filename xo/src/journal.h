// XO — undo journal. Before every change the engine records the exact prior state here,
// so "Undo" restores what this PC had, not an assumed Windows default.
//
// One text file per apply session (tab-separated, escaped):  <dir>\<yyyymmdd-hhmmss>.xoj
#pragma once
#include "engine.h"
#include <cstdio>
#include <string>
#include <vector>

namespace xo
{
    struct JournalSession
    {
        std::wstring file;
        std::string  stamp;         // 2026-11-24 03:14:07
        std::string  title;         // "Applied 12 · reverted 2"
        uint64_t     created = 0;   // file creation time resolves sessions recorded in the same second
        int          entries = 0;
        int          tweaks = 0;
        bool         undone = false;
    };

    class Journal
    {
    public:
        ~Journal() { Close(); }
        bool Open(const std::wstring& dir, const std::string& title);
        void Close();
        bool IsOpen() const { return f_ != nullptr; }
        const std::wstring& File() const { return path_; }

        void BeginTweak(const std::string& id, bool apply);
        void RegValue(Hive h, const std::string& key, const std::string& name, uint32_t type, const std::vector<uint8_t>& data);
        void RegAbsent(Hive h, const std::string& key, const std::string& name, const std::string& topCreated);
        void RegKey(Hive h, const std::string& key);
        void ServiceStart(const std::string& name, uint32_t start, bool wasRunning = false);
        void ServiceDeleted(const std::string& name, const std::wstring& backupReg);
        void TaskEnabled(const std::string& path, bool enabled);
        void TaskDeleted(const std::string& path, bool wasEnabled, const std::wstring& xmlFile);
        void Package(const std::string& name);
        void Note(const std::string& text);
        void PerformancePlanCreated();
        void Wallpaper(const std::wstring& path);

        static std::wstring DefaultDir();                            // %ProgramData%\XO\Journal (elevated) or %APPDATA%\XO\Journal
        static std::vector<std::wstring> Dirs();                    // every place sessions can live (ProgramData, AppData)
        static std::vector<JournalSession> List(const std::wstring& dir);
        static bool NewestFirst(const JournalSession& a, const JournalSession& b);
        // Undo a whole session, newest entry first. Returns counts; one-way entries are reported in `log`.
        static bool Undo(const std::wstring& file, Engine& engine, const LogFn& log, int& restored, int& failed, int& skipped);

    private:
        void Line(const std::vector<std::string>& fields);
        FILE* f_ = nullptr;
        std::wstring path_;
    };
}
