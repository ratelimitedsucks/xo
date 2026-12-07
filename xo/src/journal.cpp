#include "journal.h"
#include "sysinfo.h"
#include "util.h"
#include <windows.h>
#include <algorithm>
#include <cerrno>

namespace xo
{
    namespace
    {
        std::string Esc(const std::string& s)
        {
            std::string o;
            o.reserve(s.size());
            for (char c : s)
            {
                if (c == '\\') o += "\\\\";
                else if (c == '\t') o += "\\t";
                else if (c == '\n') o += "\\n";
                else if (c == '\r') o += "\\r";
                else o += c;
            }
            return o;
        }

        std::string Unesc(const std::string& s)
        {
            std::string o;
            o.reserve(s.size());
            for (size_t i = 0; i < s.size(); i++)
            {
                if (s[i] == '\\' && i + 1 < s.size())
                {
                    char n = s[++i];
                    o += n == 't' ? '\t' : n == 'n' ? '\n' : n == 'r' ? '\r' : n;
                }
                else o += s[i];
            }
            return o;
        }

        std::string Hex(const std::vector<uint8_t>& d)
        {
            static const char* hx = "0123456789abcdef";
            std::string o;
            o.reserve(d.size() * 2);
            for (uint8_t b : d) { o += hx[b >> 4]; o += hx[b & 15]; }
            return o;
        }

        std::vector<uint8_t> Unhex(const std::string& s)
        {
            auto v = [](char c) -> int { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : 0; };
            std::vector<uint8_t> o;
            for (size_t i = 0; i + 1 < s.size(); i += 2) o.push_back((uint8_t)(v(s[i]) << 4 | v(s[i + 1])));
            return o;
        }

        std::vector<std::string> Fields(const std::string& line)
        {
            std::vector<std::string> f;
            for (const std::string& part : Split(line, '\t')) f.push_back(Unesc(part));
            return f;
        }

        Hive HiveOf(const std::string& s) { return s == "HKCU" ? Hive::HKCU : Hive::HKLM; }
        const char* HiveStr(Hive h) { return h == Hive::HKLM ? "HKLM" : "HKCU"; }

        bool ReadLines(const std::wstring& file, std::vector<std::string>& lines)
        {
            std::vector<uint8_t> bytes;
            if (!ReadFileBytes(file, bytes)) return false;
            std::string text(bytes.begin(), bytes.end());
            for (std::string& l : Split(text, '\n'))
            {
                if (!l.empty() && l.back() == '\r') l.pop_back();
                if (!l.empty()) lines.push_back(l);
            }
            return true;
        }
    }

    // ------------------------------------------------------------------------------------------
    bool Journal::Open(const std::wstring& dir, const std::string& title)
    {
        Close();
        EnsureDir(dir);
        std::wstring base = dir + L"\\" + W(NowFileStamp());
        for (int i = 1;; i++)
        {
            path_ = base + (i == 1 ? L"" : L"-" + std::to_wstring(i)) + L".xoj";
            f_ = _wfopen(path_.c_str(), L"wbx");
            if (f_ || errno != EEXIST) break;
        }
        if (!f_) { path_.clear(); return false; }
        Line({ "XOJ", "1" });
        Line({ "STAMP", NowStamp() });
        Line({ "TITLE", title });
        Line({ "OS", Sys().Label() });
        return true;
    }

    void Journal::Close()
    {
        if (f_) { fclose(f_); f_ = nullptr; }
    }

    void Journal::Line(const std::vector<std::string>& fields)
    {
        if (!f_) return;
        std::string l;
        for (size_t i = 0; i < fields.size(); i++) { if (i) l += '\t'; l += Esc(fields[i]); }
        l += '\n';
        fwrite(l.data(), 1, l.size(), f_);
        fflush(f_);     // a crash mid-apply must not lose the undo information
    }

    void Journal::BeginTweak(const std::string& id, bool apply) { Line({ "TWEAK", id, apply ? "apply" : "revert" }); }
    void Journal::RegValue(Hive h, const std::string& key, const std::string& name, uint32_t type, const std::vector<uint8_t>& data)
    {
        Line({ "REGVAL", HiveStr(h), key, name, std::to_string(type), Hex(data) });
    }
    void Journal::RegAbsent(Hive h, const std::string& key, const std::string& name, const std::string& topCreated)
    {
        Line({ "REGNONE", HiveStr(h), key, name, topCreated });
    }
    void Journal::RegKey(Hive h, const std::string& key) { Line({ "REGKEY", HiveStr(h), key }); }
    void Journal::ServiceStart(const std::string& name, uint32_t start, bool wasRunning)
    {
        Line({ "SVCSTART", name, std::to_string(start), wasRunning ? "1" : "0" });
    }
    void Journal::ServiceDeleted(const std::string& name, const std::wstring& backupReg) { Line({ "SVCDEL", name, U(backupReg) }); }
    void Journal::TaskEnabled(const std::string& path, bool enabled) { Line({ "TASKEN", path, enabled ? "1" : "0" }); }
    void Journal::TaskDeleted(const std::string& path, bool wasEnabled, const std::wstring& xmlFile)
    {
        Line({ "TASKDEL", path, wasEnabled ? "1" : "0", U(xmlFile) });
    }
    void Journal::Package(const std::string& name) { Line({ "APPX", name }); }
    void Journal::Note(const std::string& text) { Line({ "NOTE", text }); }
    void Journal::PerformancePlanCreated() { Line({ "POWERPLAN" }); }
    void Journal::Wallpaper(const std::wstring& path) { Line({ "WALLPAPER", U(path) }); }

    // ------------------------------------------------------------------------------------------
    std::wstring Journal::DefaultDir()
    {
        return (Sys().elevated ? ProgramDataDir() : AppDataDir()) + L"\\Journal";
    }

    std::vector<std::wstring> Journal::Dirs()
    {
        std::vector<std::wstring> d;
        if (Sys().elevated) d.push_back(ProgramDataDir() + L"\\Journal");
        else
        {
            wchar_t pd[MAX_PATH];
            DWORD n = GetEnvironmentVariableW(L"ProgramData", pd, MAX_PATH);
            if (n && n < MAX_PATH) d.push_back(std::wstring(pd, n) + L"\\XO\\Journal");
        }
        d.push_back(AppDataDir() + L"\\Journal");
        return d;
    }

    std::vector<JournalSession> Journal::List(const std::wstring& dir)
    {
        std::vector<JournalSession> out;
        WIN32_FIND_DATAW fd;
        HANDLE h = FindFirstFileW((dir + L"\\*.xoj").c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE) return out;
        do
        {
            JournalSession s;
            s.file = dir + L"\\" + fd.cFileName;
            s.created = (static_cast<uint64_t>(fd.ftCreationTime.dwHighDateTime) << 32) | fd.ftCreationTime.dwLowDateTime;
            std::vector<std::string> lines;
            if (!ReadLines(s.file, lines)) continue;
            for (const std::string& l : lines)
            {
                auto f = Fields(l);
                if (f.empty()) continue;
                if (f[0] == "STAMP" && f.size() > 1) s.stamp = f[1];
                else if (f[0] == "TITLE" && f.size() > 1) s.title = f[1];
                else if (f[0] == "TWEAK") s.tweaks++;
                else if (f[0] == "UNDONE") s.undone = true;
                else if (f[0] != "XOJ" && f[0] != "OS") s.entries++;
            }
            out.push_back(s);
        } while (FindNextFileW(h, &fd));
        FindClose(h);
        std::sort(out.begin(), out.end(), NewestFirst);
        return out;
    }

    bool Journal::NewestFirst(const JournalSession& a, const JournalSession& b)
    {
        if (a.stamp != b.stamp) return a.stamp > b.stamp;
        if (a.created != b.created) return a.created > b.created;
        return a.file > b.file;
    }

    bool Journal::Undo(const std::wstring& file, Engine& e, const LogFn& log, int& restored, int& failed, int& skipped)
    {
        restored = failed = skipped = 0;
        std::vector<std::string> lines;
        if (!ReadLines(file, lines)) { if (log) log("Cannot read journal " + U(file)); return false; }
        auto say = [&](const std::string& s) { if (log) log(s); };
        // An elevated XO only replays system-wide records from journals a standard user could not have
        // written or edited. Untrusted journals still restore the current user's own (HKCU) values.
        const bool trusted = e.Options().sandbox || !Sys().elevated || TrustedOwner(file);
        if (!trusted) say("  ! this journal is not owned by Administrators: only your own (HKCU) settings will be restored from it");

        bool reloadCursors = false;
        for (auto it = lines.rbegin(); it != lines.rend(); ++it)
        {
            auto f = Fields(*it);
            if (f.empty()) continue;
            const std::string& k = f[0];
            std::string err;
            bool ok = true, counted = true;
            const bool systemWide = !((k == "REGVAL" || k == "REGNONE" || k == "REGKEY") && f.size() >= 2 && f[1] == "HKCU");
            if (!trusted && systemWide && k != "NOTE" && k != "APPX" && k != "SVCDEL" && k != "TWEAK" && k != "STAMP" && k != "TITLE" && k != "OS" && k != "XOJ" && k != "UNDONE")
            {
                skipped++;
                continue;
            }
            if (k == "REGVAL" && f.size() >= 6)
                ok = e.RestoreRegValue(HiveOf(f[1]), f[2], f[3], (uint32_t)strtoul(f[4].c_str(), nullptr, 10), Unhex(f[5]), err);
            else if (k == "REGNONE" && f.size() >= 5)
                ok = e.RestoreRegAbsent(HiveOf(f[1]), f[2], f[3], f[4], err);
            else if (k == "REGKEY" && f.size() >= 3)
                counted = false;     // keys are recreated by their REGVAL lines; empty keys are not worth restoring
            else if (k == "POWERPLAN")
                ok = e.UndoPerformancePlan(err);
            else if (k == "WALLPAPER" && f.size() >= 2)
                ok = e.SetWallpaper(W(f[1]), err);
            else if (k == "SVCSTART" && f.size() >= 3)
                ok = e.RestoreServiceStart(f[1], (uint32_t)strtoul(f[2].c_str(), nullptr, 10), err, f.size() >= 4 && f[3] == "1");
            else if (k == "TASKEN" && f.size() >= 3)
                ok = e.RestoreTaskEnabled(f[1], f[2] == "1", err);
            else if (k == "TASKDEL" && f.size() >= 4)
            {
                ok = e.RestoreTaskXml(f[1], W(f[3]), err);
                if (ok && f[2] == "0") e.RestoreTaskEnabled(f[1], false, err);
            }
            else if (k == "SVCDEL" && f.size() >= 2)
            {
                say("  - service " + f[1] + " was deleted; re-import " + (f.size() > 2 && !f[2].empty() ? f[2] : std::string("(no backup)")) + " and restart to restore it");
                skipped++; counted = false;
            }
            else if (k == "APPX" && f.size() >= 2)
            {
                say("  - app " + f[1] + " was removed; reinstall it from the Microsoft Store if you want it back");
                skipped++; counted = false;
            }
            else if (k == "NOTE" && f.size() >= 2)
            {
                say("  - not undoable automatically: " + f[1]);
                skipped++; counted = false;
            }
            else counted = false;

            if (!counted) continue;
            if (ok)
            {
                if ((k == "REGVAL" || k == "REGNONE") && f[1] == "HKCU" && Lower(f[2]) == "control panel\\cursors")
                    reloadCursors = true;
                restored++;
            }
            else { failed++; say("  ! " + err); }
        }
        if (reloadCursors && trusted)
        {
            std::string err;
            if (!e.ReloadCursors(err)) { failed++; say("  ! " + err); }
        }
        // Only a fully successful undo closes the session; otherwise it stays available to retry.
        if (failed == 0)
        if (FILE* fp = _wfopen(file.c_str(), L"ab"))
        {
            std::string l = "UNDONE\t" + NowStamp() + "\n";
            fwrite(l.data(), 1, l.size(), fp);
            fclose(fp);
        }
        return failed == 0;
    }
}
