// xo-cli.exe: console-subsystem twin of XO.exe's headless mode, so scripts and agents get
// synchronous runs and normal stdout. Same code, same flags (see cli.h).
#include "cli.h"
#include <windows.h>
#include <shellapi.h>
#include <objbase.h>

int wmain(int argc, wchar_t** argv)
{
    SetConsoleOutputCP(CP_UTF8);
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    std::vector<std::wstring> a;
    for (int i = 1; i < argc; i++) a.push_back(argv[i]);
    if (a.empty()) a.push_back(L"--help");
    int rc = cli::Run(a, false);
    CoUninitialize();
    return rc;
}
