#include "cli.h"
#include "bench.h"
#include "catalog.h"
#include "look.h"
#include "engine.h"
#include "journal.h"
#include "sandbox.h"
#include "sysinfo.h"
#include "util.h"
#include <windows.h>
#include <algorithm>
#include <cstdio>
#include <set>

using namespace xo;

namespace cli
{
    static HANDLE g_out = INVALID_HANDLE_VALUE;

    static void Out(const std::string& s)
    {
        if (g_out == INVALID_HANDLE_VALUE || !g_out) return;
        DWORD mode = 0, n = 0;
        std::string line = s + "\n";
        if (GetConsoleMode(g_out, &mode))
        {
            std::wstring w = W(line);
            WriteConsoleW(g_out, w.c_str(), (DWORD)w.size(), &n, nullptr);
        }
        else WriteFile(g_out, line.data(), (DWORD)line.size(), &n, nullptr);
    }

    static std::string J(const std::string& s)
    {
        std::string o = "\"";
        for (unsigned char c : s)
        {
            if (c == '"') o += "\\\"";
            else if (c == '\\') o += "\\\\";
            else if (c == '\n') o += "\\n";
            else if (c == '\r') o += "\\r";
            else if (c == '\t') o += "\\t";
            else if (c < 0x20) o += Fmt("\\u%04x", c);
            else o += (char)c;
        }
        return o + "\"";
    }

    static const char* CatId(Category c)
    {
        static const char* ids[] = { "privacy", "ai", "services", "tasks", "performance", "interface", "explorer", "context-menu", "apps", "security", "updates", "system" };
        return ids[(int)c];
    }
    static const char* TierId(Tier t) { return t == Tier::Recommended ? "recommended" : t == Tier::Aggressive ? "aggressive" : "destructive"; }
    static const char* SrcId(Source s)
    {
        switch (s)
        {
        case Source::XLiteImage: return "xlite-image";
        case Source::XLiteSetup: return "xlite-setup";
        case Source::XLiteToolkit: return "xlite-toolkit";
        case Source::Microsoft: return "microsoft";
        case Source::Community: return "community";
        }
        return "";
    }
    static const char* StateId(State s)
    {
        switch (s)
        {
        case State::Unknown: return "unknown";
        case State::Applied: return "applied";
        case State::NotApplied: return "not-applied";
        case State::Partial: return "partial";
        case State::NotPresent: return "not-present";
        case State::NotApplicable: return "not-applicable";
        }
        return "";
    }
    static const char* ProbeId(ProbeResult r)
    {
        switch (r)
        {
        case ProbeResult::Match: return "match";
        case ProbeResult::Differs: return "differs";
        case ProbeResult::Absent: return "absent";
        default: return "unobservable";
        }
    }

    static std::string Arg(const std::vector<std::wstring>& a, const wchar_t* flag)
    {
        for (size_t i = 0; i + 1 < a.size(); i++) if (_wcsicmp(a[i].c_str(), flag) == 0) return U(a[i + 1]);
        return {};
    }
    static bool Has(const std::vector<std::wstring>& a, const wchar_t* flag)
    {
        for (auto& s : a) if (_wcsicmp(s.c_str(), flag) == 0) return true;
        return false;
    }

    bool IsCliInvocation(const std::vector<std::wstring>& a)
    {
        static const wchar_t* flags[] = { L"--list", L"--check", L"--scan", L"--apply", L"--revert", L"--undo", L"--bench", L"--look", L"--help", L"-h", L"/?" };
        for (auto* f : flags) if (Has(a, f)) return true;
        return false;
    }

    static std::string Header()
    {
        return "\"xo\": \"1.0\", \"os\": " + J(Sys().Label()) + Fmt(", \"build\": %u, \"ubr\": %u, \"elevated\": %s, \"time\": ", Sys().build, Sys().ubr, Sys().elevated ? "true" : "false") + J(NowStamp());
    }

    static void Report(const std::string& path, const std::string& json)
    {
        if (path.empty()) return;
        if (WriteFileText(W(path), json)) Out("report: " + path);
        else Out("! could not write report " + path);
    }

    static std::vector<const Tweak*> Select(const std::vector<Tweak>& cat, const std::string& spec, std::string& err)
    {
        std::vector<const Tweak*> out;
        std::set<std::string> seen;
        for (std::string part : Split(spec, ','))
        {
            part = Trim(part);
            if (part.empty()) continue;
            if (const PresetInfo* p = FindPreset(part))
            {
                for (const Tweak& t : cat) if (InPreset(t, *p) && seen.insert(t.id).second) out.push_back(&t);
                continue;
            }
            bool found = false;
            for (const Tweak& t : cat)
                if (t.id == part) { found = true; if (seen.insert(t.id).second) out.push_back(&t); }
            if (!found) { err = "unknown tweak or preset: " + part; return {}; }
        }
        return out;
    }

    int Run(const std::vector<std::wstring>& a, bool attachConsole)
    {
        g_out = GetStdHandle(STD_OUTPUT_HANDLE);
        if ((g_out == nullptr || g_out == INVALID_HANDLE_VALUE) && attachConsole && AttachConsole(ATTACH_PARENT_PROCESS))
            g_out = CreateFileW(L"CONOUT$", GENERIC_WRITE, FILE_SHARE_WRITE | FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);

        if (Has(a, L"--help") || Has(a, L"-h") || Has(a, L"/?"))
        {
            Out("XO 1.0 - Windows optimizer (headless mode)\n"
                "  --list | --check | --scan\n"
                "  --apply <preset|id,...> [--revert id,...] [--dry-run] [--yes] [--no-restore-point] [--force]\n"
                "  --undo <file.xoj|last>\n"
                "  --look status|install|remove [--only startallback,everything,openshell,explorerblurmica,explorer-toolbar,explorer-mica]\n"
                "  --bench before|after|fps|diff [--quick|--thorough] [--no-fps]   (diff = compare saved before/after)\n"
                "  --sandbox    use HKCU\\Software\\XO-Sandbox instead of the real system\n"
                "  --report <file.json>\n"
                "presets: essentials, privacy, performance, xlite-look, xlite-full\n"
                "exit: 0 ok, 1 catalog problems, 2 failures, 3 needs administrator, 4 bad arguments");
            return 0;
        }

        const std::string report = Arg(a, L"--report");

        if (Has(a, L"--look"))
        {
            const std::string what = Lower(Arg(a, L"--look"));
            const bool sb = Has(a, L"--sandbox");
            look::SetSandbox(sb);
            look::Options o;
            o.sandbox = sb;
            const std::string only = Lower(Arg(a, L"--only"));
            if (!only.empty())
                for (int i = 0; i < (int)look::Comp::Count; i++) o.comps[i] = ("," + only + ",").find("," + std::string(look::Pkg((look::Comp)i).id) + ",") != std::string::npos;
            else if (what == "install" && !sb)
                for (int i = 0; i < (int)look::Comp::Count; i++) o.comps[i] = look::DefaultSelected((look::Comp)i);
            o.log = [](const std::string& s) { Out(s); };
            std::string json = "{" + Header() + ", \"look\": [";
            auto status = [&]() {
                for (int i = 0; i < (int)look::Comp::Count; i++)
                {
                    const look::Package& p = look::Pkg((look::Comp)i);
                    const look::CompState st = look::Detect((look::Comp)i);
                    Out(Fmt("  %-18s %-10s %s%s%s", p.name, p.version, look::StatusLabel(st.status), st.byXO ? " (by XO)" : "", st.detail.empty() ? "" : (" - " + st.detail).c_str()));
                    json += std::string(i ? ", " : "") + "{\"id\": " + J(p.id) + ", \"status\": " + J(look::StatusLabel(st.status)) + ", \"by_xo\": " + (st.byXO ? "true" : "false") + "}";
                }
            };
            if (what == "status") { status(); Report(report, json + "]}\n"); return 0; }
            if (what != "install" && what != "remove") { Out("--look needs status, install or remove"); return 4; }
            if (!sb && !Sys().elevated) { Out("needs administrator (run from an elevated terminal)"); return 3; }
            look::Result r = what == "install" ? look::Install(o) : look::Remove(o);
            for (auto& t : r.perTool) Out("  " + t.first + ": " + t.second);
            status();
            Report(report, json + "], \"ok\": " + (r.ok ? "true" : "false") + "}\n");
            return r.ok ? 0 : 2;
        }

        if (Has(a, L"--bench"))
        {
            const std::string what = Lower(Arg(a, L"--bench"));
            bench::Options o;
            if (Has(a, L"--quick")) { o.idleSeconds = 15; o.runs = 1; o.frameSeconds = 8; }
            else if (Has(a, L"--thorough")) { o.idleSeconds = 45; o.runs = 3; o.frameSeconds = 15; }
            o.frameTest = !Has(a, L"--no-fps");
            if (what == "after") { bench::Snapshot b0; if (bench::Load(bench::PathFor("before"), b0)) o.gpuLoad = b0.gpuLoad; }
            std::string last;
            o.progress = [&](float, const std::string& phase, float) { if (phase != last) { last = phase; if (phase.find(" left)") == std::string::npos) Out("  " + phase); } };
            auto print = [](const bench::Snapshot& s) {
                for (const bench::Metric& m : s.metrics)
                {
                    const bench::MetricDef* d = bench::Def(m.id);
                    if (!d) continue;
                    std::string value = m.available ? bench::FormatValue(*d, m.value) : "n/a";
                    if (m.available && m.spread > 0) value += Fmt("  (spread %.*f)", d->decimals, m.spread);
                    if (!m.note.empty()) value += "  (" + m.note + ")";
                    Out(Fmt("  %-34s %s", d->label, value.c_str()));
                }
            };
            if (what == "diff")
            {
                bench::Snapshot b0, b1;
                if (!bench::Load(bench::PathFor("before"), b0) || !bench::Load(bench::PathFor("after"), b1)) { Out("need saved before and after snapshots"); return 4; }
                for (const bench::DiffRow& r : bench::Diff(b0, b1))
                {
                    static const char* v[] = { "better", "WORSE", "same", "n/a" };
                    if (r.v == bench::Verdict::Unavailable) { Out(Fmt("  %-34s n/a", r.def->label)); continue; }
                    Out(Fmt("  %-34s %12s -> %-12s %-6s", r.def->label, bench::FormatValue(*r.def, r.before->value).c_str(), bench::FormatValue(*r.def, r.after->value).c_str(), v[(int)r.v]));
                }
                Report(report, bench::DiffJson(b0, b1));
                return 0;
            }
            if (what != "before" && what != "after" && what != "fps") { Out("--bench needs before, after, fps or diff"); return 4; }
            std::vector<Tweak> cat0 = BuildCatalog();
            std::string applied;
            if (what != "fps")
            {
                Engine e0; e0.Init(); e0.RefreshPackages();
                for (const Tweak& t : cat0) if (e0.Detect(t) == State::Applied) applied += (applied.empty() ? "" : ",") + t.id;
            }
            Out("measuring (" + std::string(what == "fps" ? "FPS stress test" : "leave the PC idle") + ")...");
            bench::Snapshot s = what == "fps" ? bench::FrameTest(o) : bench::Capture(o, what, applied);
            bench::Save(s, bench::PathFor(what));
            print(s);
            if (what == "after")
            {
                bench::Snapshot b0;
                if (bench::Load(bench::PathFor("before"), b0)) { Report(report, bench::DiffJson(b0, s)); Out("compare: xo-cli --bench diff"); return 0; }
            }
            Report(report, bench::ToJson(s) + "\n");
            return 0;
        }
        const bool sandbox = Has(a, L"--sandbox");
        std::vector<Tweak> cat = BuildCatalog();

        if (Has(a, L"--check"))
        {
            auto probs = ValidateCatalog(cat);
            for (auto& p : probs) Out("problem: " + p);
            Out(Fmt("%zu tweaks, %zu problems", cat.size(), probs.size()));
            std::string json = "{" + Header() + Fmt(", \"tweaks\": %zu, \"problems\": [", cat.size());
            for (size_t i = 0; i < probs.size(); i++) json += (i ? ", " : "") + J(probs[i]);
            Report(report, json + "]}\n");
            return probs.empty() ? 0 : 1;
        }

        if (Has(a, L"--list"))
        {
            std::string json = "{" + Header() + ", \"presets\": [";
            for (int i = 0; i < kPresetCount; i++) json += std::string(i ? ", " : "") + J(kPresets[i].id);
            json += "], \"tweaks\": [\n";
            for (size_t i = 0; i < cat.size(); i++)
            {
                const Tweak& t = cat[i];
                json += Fmt("  {\"id\": %s, \"name\": %s, \"summary\": %s, \"category\": \"%s\", \"tier\": \"%s\", \"source\": \"%s\", \"min_build\": %u, \"max_build\": %u, ",
                            J(t.id).c_str(), J(t.name).c_str(), J(t.summary).c_str(), CatId(t.cat), TierId(t.tier), SrcId(t.src), t.minBuild, t.maxBuild);
                json += Fmt("\"one_way\": %s, \"needs_admin\": %s, \"reboot\": %s, \"toolkit\": %s, \"presets\": [",
                            OneWay(t) ? "true" : "false", Engine::NeedsAdmin(t) ? "true" : "false", (t.flags & F_REBOOT) ? "true" : "false", (t.flags & F_TOOLKIT) ? "true" : "false");
                bool first = true;
                for (int p = 0; p < kPresetCount; p++) if (InPreset(t, kPresets[p])) { json += std::string(first ? "" : ", ") + J(kPresets[p].id); first = false; }
                json += "], \"apply\": [";
                for (size_t k = 0; k < t.apply.size(); k++) json += (k ? ", " : "") + J(Engine::Describe(t.apply[k]));
                json += "], \"revert\": [";
                auto rv = Engine::RevertActions(t);
                for (size_t k = 0; k < rv.size(); k++) json += (k ? ", " : "") + J(Engine::Describe(rv[k]));
                json += "]}" + std::string(i + 1 < cat.size() ? ",\n" : "\n");
                Out(Fmt("%-28s %-12s %-12s %s", t.id.c_str(), CatId(t.cat), TierId(t.tier), t.name.c_str()));
            }
            json += "]}\n";
            Report(report, json);
            return 0;
        }

        EngineOptions eo;
        if (sandbox) { eo.sandbox = true; eo.sandboxKey = L"Software\\XO-Sandbox"; eo.build = 26200; eo.backupDir = AppDataDir() + L"\\SandboxBackups"; }
        Engine e(eo);
        e.Init();
        e.applyForce = Has(a, L"--force");
        if (sandbox)
        {
            HKEY k = nullptr;
            if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\XO-Sandbox", 0, KEY_READ, &k) != ERROR_SUCCESS)
            {
                Out("seeding sandbox HKCU\\Software\\XO-Sandbox (stock baseline)");
                SeedSandbox(e, cat, 7, 0.0f, 0.0f);
            }
            else RegCloseKey(k);
        }
        const std::wstring jdir = sandbox ? AppDataDir() + L"\\SandboxJournal" : Journal::DefaultDir();

        auto scanJson = [&](const std::vector<const Tweak*>* only) {
            e.RefreshPackages();
            std::string json = "{" + Header() + Fmt(", \"sandbox\": %s, \"tweaks\": [\n", sandbox ? "true" : "false");
            int counts[6] = {};
            bool first = true;
            for (const Tweak& t : cat)
            {
                if (only)
                {
                    bool in = false;
                    for (const Tweak* p : *only) in |= p == &t;
                    if (!in) continue;
                }
                std::vector<Probe> pr;
                State s = e.Detect(t, &pr);
                counts[(int)s]++;
                json += std::string(first ? "" : ",\n") + Fmt("  {\"id\": %s, \"state\": \"%s\", \"probes\": [", J(t.id).c_str(), StateId(s));
                first = false;
                const auto& list = t.detect.empty() ? t.apply : t.detect;
                for (size_t k = 0; k < pr.size() && k < list.size(); k++)
                    json += std::string(k ? ", " : "") + "{\"action\": " + J(Engine::Describe(list[k])) + ", \"result\": \"" + ProbeId(pr[k].r) + "\", \"current\": " + J(pr[k].current) + "}";
                json += "]}";
                Out(Fmt("%-28s %s", t.id.c_str(), StateId(s)));
            }
            json += "\n], \"summary\": {" + Fmt("\"applied\": %d, \"not_applied\": %d, \"partial\": %d, \"not_present\": %d, \"not_applicable\": %d, \"unknown\": %d",
                                                counts[(int)State::Applied], counts[(int)State::NotApplied], counts[(int)State::Partial],
                                                counts[(int)State::NotPresent], counts[(int)State::NotApplicable], counts[(int)State::Unknown]) + "}}\n";
            Out(Fmt("applied %d, not applied %d, partial %d, not present %d, n/a %d, unknown %d", counts[(int)State::Applied], counts[(int)State::NotApplied],
                    counts[(int)State::Partial], counts[(int)State::NotPresent], counts[(int)State::NotApplicable], counts[(int)State::Unknown]));
            return json;
        };

        if (Has(a, L"--scan"))
        {
            Report(report, scanJson(nullptr));
            return 0;
        }

        if (Has(a, L"--undo"))
        {
            std::string f = Arg(a, L"--undo");
            std::wstring file = W(f);
            if (f == "last" || f.empty())
            {
                auto sessions = Journal::List(jdir);
                if (!sandbox)
                    for (const std::wstring& d : Journal::Dirs())
                        if (_wcsicmp(d.c_str(), jdir.c_str()) != 0) for (auto& x : Journal::List(d)) sessions.push_back(x);
                std::sort(sessions.begin(), sessions.end(), Journal::NewestFirst);
                file.clear();
                for (auto& s : sessions) if (!s.undone) { file = s.file; break; }
                if (file.empty()) { Out("no session to undo in " + U(jdir)); return 4; }
            }
            if (!sandbox && !Sys().elevated) { Out("needs administrator (run from an elevated terminal)"); return 3; }
            int ok = 0, failed = 0, skipped = 0;
            if (!Journal::Undo(file, e, [](const std::string& l) { Out(l); }, ok, failed, skipped) && ok == 0 && failed == 0) return 4;
            e.BroadcastSettingsChange();
            Out(Fmt("undo: %d restored, %d failed, %d not undoable", ok, failed, skipped));
            Report(report, "{" + Header() + Fmt(", \"undo\": %s, \"restored\": %d, \"failed\": %d, \"skipped\": %d}\n", J(U(file)).c_str(), ok, failed, skipped));
            return failed ? 2 : 0;
        }

        const std::string applySpec = Arg(a, L"--apply"), revertSpec = Arg(a, L"--revert");
        if (applySpec.empty() && revertSpec.empty()) { Out("nothing to do; see --help"); return 4; }
        std::string err;
        auto ap = Select(cat, applySpec, err);
        if (!err.empty()) { Out(err); return 4; }
        auto rv = Select(cat, revertSpec, err);
        if (!err.empty()) { Out(err); return 4; }
        const bool dry = Has(a, L"--dry-run");
        auto applicable = [&](const Tweak& t) { return sandbox || SupportsBuild(t, e.Options().build); };
        bool destructive = false, admin = false;
        for (auto* t : ap) if (applicable(*t)) { destructive |= t->tier == Tier::Destructive; admin |= Engine::NeedsAdmin(*t); }
        for (auto* t : rv)
        {
            if (!applicable(*t)) continue;
            admin |= Engine::NeedsAdmin(*t);
            if (OneWay(*t)) { Out("cannot revert " + t->id + ": it is one-way (use --undo with its journal, or a restore point)"); return 4; }
        }
        if (destructive && !Has(a, L"--yes") && !dry) { Out("the selection includes Destructive tweaks; add --yes to confirm"); return 4; }
        if (admin && !Sys().elevated && !sandbox && !dry) { Out("needs administrator (run from an elevated terminal)"); return 3; }

        if (dry)
        {
            auto printPlan = [&](const Tweak& t, bool apply) {
                if (!applicable(t)) { Out("skip   " + t.id + " (not for this Windows build)"); return; }
                Out(std::string(apply ? "apply  " : "revert ") + t.id);
                for (const Action& x : apply ? t.apply : Engine::RevertActions(t)) Out("    " + Engine::Describe(x));
            };
            for (auto* t : rv) printPlan(*t, false);
            for (auto* t : ap) printPlan(*t, true);
            return 0;
        }

        Journal j;
        if (!j.Open(jdir, Fmt("CLI: %zu applied, %zu reverted", ap.size(), rv.size())))
        {
            Out("cannot create the undo journal in " + U(jdir) + "; nothing was changed");
            return 2;
        }
        std::string rpErr;
        bool rpOk = false;
        if (admin && !sandbox && !Has(a, L"--no-restore-point"))
        {
            rpOk = e.CreateRestorePoint("XO - before changes (CLI)", rpErr);
            Out(rpOk ? "restore point created" : "restore point not created: " + rpErr);
        }
        int okN = 0, failN = 0, skipN = 0, blockN = 0;
        std::string results;
        auto runOne = [&](const Tweak& t, bool apply) {
            if (!applicable(t))
            {
                Out("skip   " + t.id + " (not for this Windows build)");
                skipN++;
                results += std::string(results.empty() ? "" : ",\n") + "  {\"id\": " + J(t.id) + ", \"result\": \"skipped\"}";
                return;
            }
            Out(std::string(apply ? "apply  " : "revert ") + t.id);
            j.BeginTweak(t.id, apply);
            std::vector<std::string> errs;
            bool hardFail = false;
            for (const Action& x : apply ? t.apply : Engine::RevertActions(t))
            {
                std::string e2;
                if (!e.Run(x, &j, e2, [](const std::string& l) { Out(l); }))
                {
                    if (!e.LastActionBlockedByOS()) hardFail = true;
                    errs.push_back(Engine::Describe(x) + ": " + e2);
                    Out("    ! " + errs.back());
                }
            }
            SimulateCommandEffects(e, t, apply);
            for (const Action& x : apply ? t.apply : Engine::RevertActions(t)) if (x.op == Op::AppxRemove) { e.RefreshPackages(); break; }
            State s = e.Detect(t);
            const bool good = errs.empty();
            const bool blocked = !good && !hardFail;   // every failure was Windows refusing, not XO
            const char* resultId = good ? "ok" : blocked ? "blocked" : "failed";
            if (good) okN++; else if (blocked) blockN++; else failN++;
            std::string r = "  {\"id\": " + J(t.id) + ", \"direction\": \"" + (apply ? "apply" : "revert") + "\", \"result\": \"" + resultId +
                            "\", \"state_after\": \"" + StateId(s) + "\", \"errors\": [";
            for (size_t k = 0; k < errs.size(); k++) r += (k ? ", " : "") + J(errs[k]);
            results += std::string(results.empty() ? "" : ",\n") + r + "]}";
            Out(Fmt("       -> %s", StateId(s)));
        };
        e.RefreshPackages();
        for (auto* t : rv) runOne(*t, false);
        for (auto* t : ap) runOne(*t, true);
        j.Close();
        e.BroadcastSettingsChange();
        Out(Fmt("done: %d ok, %d blocked by Windows, %d failed, %d skipped  (journal %s)", okN, blockN, failN, skipN, U(j.File()).c_str()));
        Report(report, "{" + Header() + Fmt(", \"sandbox\": %s, \"restore_point\": %s, \"journal\": %s, \"ok\": %d, \"blocked\": %d, \"failed\": %d, \"skipped\": %d, \"results\": [\n",
                                            sandbox ? "true" : "false", rpOk ? "true" : "false", J(U(j.File())).c_str(), okN, blockN, failN, skipN) + results + "\n]}\n");
        return failN ? 2 : 0;
    }
}
