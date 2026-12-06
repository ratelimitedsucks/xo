#include "sandbox.h"
#include "util.h"
#include <windows.h>
#include <algorithm>

namespace xo
{
    static void WriteDword(const std::wstring& path, const wchar_t* name, DWORD v)
    {
        HKEY k = nullptr;
        if (RegCreateKeyExW(HKEY_CURRENT_USER, path.c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) == ERROR_SUCCESS)
        {
            RegSetValueExW(k, name, 0, REG_DWORD, (const BYTE*)&v, sizeof(v));
            RegCloseKey(k);
        }
    }

    static void CreateKey(const std::wstring& path)
    {
        HKEY k = nullptr;
        if (RegCreateKeyExW(HKEY_CURRENT_USER, path.c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) == ERROR_SUCCESS) RegCloseKey(k);
    }

    void SeedBaseline(Engine& e, const Tweak& t)
    {
        const std::wstring root = e.Options().sandboxKey;
        auto hivePath = [&](Hive h, const std::string& key) { return root + (h == Hive::HKLM ? L"\\HKLM\\" : L"\\HKCU\\") + W(key); };
        std::string err;
        for (const Action& a : t.apply)
        {
            switch (a.op)
            {
            case Op::RegSet:
            {
                // Stock Windows almost never has the policy value: start from "not set".
                HKEY k = nullptr;
                if (RegOpenKeyExW(HKEY_CURRENT_USER, hivePath(a.hive, a.key).c_str(), 0, KEY_SET_VALUE, &k) == ERROR_SUCCESS)
                {
                    RegDeleteValueW(k, W(a.name).c_str());
                    RegCloseKey(k);
                }
                break;
            }
            case Op::RegDel:
                WriteDword(hivePath(a.hive, a.key), W(a.name).c_str(), 1);
                break;
            case Op::RegDelKey:
                WriteDword(hivePath(a.hive, a.key), L"XOSeed", 1);
                break;
            case Op::SvcStart:
                WriteDword(hivePath(Hive::HKLM, "SYSTEM\\CurrentControlSet\\Services\\" + a.key), L"Start",
                           a.num == START_MANUAL ? START_AUTO : (a.num == START_AUTO ? START_MANUAL : START_MANUAL));
                break;
            case Op::SvcDelete:
                WriteDword(hivePath(Hive::HKLM, "SYSTEM\\CurrentControlSet\\Services\\" + a.key), L"Start", START_MANUAL);
                break;
            case Op::TaskEnable:
                WriteDword(hivePath(Hive::HKLM, "XO-SandboxTasks\\" + a.key), L"Enabled", 0);
                break;
            case Op::TaskDisable:
            case Op::TaskDelete:
                WriteDword(hivePath(Hive::HKLM, "XO-SandboxTasks\\" + a.key), L"Enabled", 1);
                break;
            case Op::AppxRemove:
            {
                std::string n = a.key;
                if (!n.empty() && n.back() == '*') n.pop_back();
                CreateKey(root + L"\\Packages\\" + W(n));
                break;
            }
            default: break;
            }
        }
        // Detect lists may probe registry values the apply list doesn't set directly (command tweaks).
        for (const Action& a : t.detect)
            if (a.op == Op::RegDel) WriteDword(hivePath(a.hive, a.key), W(a.name).c_str(), 1);
            else if (a.op == Op::RegDelKey) WriteDword(hivePath(a.hive, a.key), L"XOSeed", 1);
        for (const Action& a : t.detect)
            if (a.op == Op::RegSet)
            {
                HKEY k = nullptr;
                if (RegOpenKeyExW(HKEY_CURRENT_USER, hivePath(a.hive, a.key).c_str(), 0, KEY_SET_VALUE, &k) == ERROR_SUCCESS)
                {
                    RegDeleteValueW(k, W(a.name).c_str());
                    RegCloseKey(k);
                }
            }
    }

    void SimulateCommandEffects(Engine& e, const Tweak& t, bool apply)
    {
        if (!e.Options().sandbox) return;
        auto hasCmd = [](const std::vector<Action>& v) {
            for (const Action& a : v) if (a.op == Op::Cmd || a.op == Op::PowerShell) return true;
            return false;
        };
        const std::vector<Action> rev = Engine::RevertActions(t);
        if (!hasCmd(apply ? t.apply : rev)) return;
        std::string err;
        if (apply)
        {
            for (const Action& a : t.detect.empty() ? t.apply : t.detect)
                if (a.op == Op::RegSet || a.op == Op::RegDel || a.op == Op::RegDelKey) e.Run(a, nullptr, err, nullptr);
        }
        else
        {
            Tweak probeOnly;
            probeOnly.apply = t.detect.empty() ? t.apply : t.detect;
            SeedBaseline(e, probeOnly);
        }
    }

    void SeedSandbox(Engine& e, const std::vector<Tweak>& c, uint32_t seed, float appliedShare, float partialShare)
    {
        for (const Tweak& t : c) SeedBaseline(e, t);
        e.RefreshPackages();
        uint32_t s = seed ? seed : 1;
        auto rnd = [&]() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float)(s & 0xFFFFFF) / (float)0x1000000; };
        std::string err;
        for (const Tweak& t : c)
        {
            float r = rnd();
            if (t.tier == Tier::Destructive) continue;    // a demo PC looks like near-stock Windows, not a gutted one
            if (r < appliedShare)
            {
                for (const Action& a : t.apply) e.Run(a, nullptr, err, nullptr);
                SimulateCommandEffects(e, t, true);
            }
            else if (r < appliedShare + partialShare && t.apply.size() > 1)
            {
                e.Run(t.apply[0], nullptr, err, nullptr);
            }
        }
        e.RefreshPackages();
    }

    void WipeSandbox(const std::wstring& key)
    {
        RegDeleteTreeW(HKEY_CURRENT_USER, key.c_str());
        RegDeleteKeyW(HKEY_CURRENT_USER, key.c_str());
    }

    static void Walk(HKEY root, const std::wstring& path, std::vector<std::string>& out)
    {
        HKEY k = nullptr;
        if (RegOpenKeyExW(root, path.c_str(), 0, KEY_READ, &k) != ERROR_SUCCESS) return;
        for (DWORD i = 0;; i++)
        {
            wchar_t name[16384]; DWORD nlen = 16384, type = 0;
            BYTE data[8192]; DWORD size = sizeof(data);
            LONG r = RegEnumValueW(k, i, name, &nlen, nullptr, &type, data, &size);
            if (r == ERROR_NO_MORE_ITEMS) break;
            if (r != ERROR_SUCCESS) continue;
            std::string hex;
            static const char* hx = "0123456789abcdef";
            for (DWORD b = 0; b < size; b++) { hex += hx[data[b] >> 4]; hex += hx[data[b] & 15]; }
            out.push_back(U(path) + "|" + U(std::wstring(name, nlen)) + "|" + std::to_string(type) + "|" + hex);
        }
        std::vector<std::wstring> subs;
        for (DWORD i = 0;; i++)
        {
            wchar_t name[256]; DWORD n = 256;
            if (RegEnumKeyExW(k, i, name, &n, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
            subs.push_back(std::wstring(name, n));
        }
        RegCloseKey(k);
        for (auto& sname : subs) Walk(root, path + L"\\" + sname, out);
    }

    std::vector<std::string> SnapshotSandbox(const std::wstring& key)
    {
        std::vector<std::string> out;
        Walk(HKEY_CURRENT_USER, key, out);
        std::sort(out.begin(), out.end());
        return out;
    }
}
