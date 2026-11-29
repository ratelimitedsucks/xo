#include "startup.h"
#include "engine.h"
#include "sysinfo.h"
#include "util.h"

#include <windows.h>
#include <oleauto.h>
#include <shellapi.h>
#include <wbemidl.h>
#include <winrt/base.h>
#include <thread>

namespace xo
{
    namespace
    {
        enum class RestoreInventory { Existing, Empty, AccessDenied, Unavailable };

        struct Bstr
        {
            explicit Bstr(const wchar_t* text) : value(SysAllocString(text)) {}
            ~Bstr() { SysFreeString(value); }
            BSTR value;
        };

        RestoreInventory Failure(HRESULT hr)
        {
            return hr == E_ACCESSDENIED || hr == static_cast<HRESULT>(WBEM_E_ACCESS_DENIED)
                ? RestoreInventory::AccessDenied : RestoreInventory::Unavailable;
        }

        RestoreInventory FindRestorePoint()
        {
            winrt::com_ptr<IWbemLocator> locator;
            HRESULT hr = CoCreateInstance(CLSID_WbemLocator, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(locator.put()));
            if (FAILED(hr)) return Failure(hr);

            Bstr scope(L"ROOT\\DEFAULT");
            winrt::com_ptr<IWbemServices> services;
            hr = locator->ConnectServer(scope.value, nullptr, nullptr, nullptr, WBEM_FLAG_CONNECT_USE_MAX_WAIT,
                                        nullptr, nullptr, services.put());
            if (FAILED(hr)) return Failure(hr);
            hr = CoSetProxyBlanket(services.get(), RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, nullptr,
                                   RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE, nullptr, EOAC_NONE);
            if (FAILED(hr)) return Failure(hr);

            Bstr dialect(L"WQL"), query(L"SELECT SequenceNumber FROM SystemRestore");
            winrt::com_ptr<IEnumWbemClassObject> points;
            hr = services->ExecQuery(dialect.value, query.value, WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY,
                                     nullptr, points.put());
            if (FAILED(hr)) return Failure(hr);
            ULONG count = 0;
            winrt::com_ptr<IWbemClassObject> point;
            hr = points->Next(3500, 1, point.put(), &count);
            if (FAILED(hr)) return Failure(hr);
            if (count) return RestoreInventory::Existing;
            return hr == WBEM_S_FALSE ? RestoreInventory::Empty : RestoreInventory::Unavailable;
        }

        StartupState CheckAndCreate()
        {
            // An elevated helper rechecks the inventory, including after waiting for another XO instance.
            HANDLE mutex = CreateMutexW(nullptr, FALSE, L"Local\\XO.StartupRestore");
            if (!mutex) return StartupState::Unavailable;
            const DWORD wait = WaitForSingleObject(mutex, 30000);
            StartupState state = StartupState::Unavailable;
            if (wait == WAIT_OBJECT_0 || wait == WAIT_ABANDONED)
            {
                const RestoreInventory probe = FindRestorePoint();
                if (probe == RestoreInventory::Existing) state = StartupState::Existing;
                if (probe == RestoreInventory::Empty)
                {
                    Engine engine;
                    std::string error;
                    if (engine.Init() && engine.CreateRestorePoint("XO - initial restore point", error))
                        state = StartupState::Created;
                }
                ReleaseMutex(mutex);
            }
            CloseHandle(mutex);
            return state;
        }

        StartupState ElevatedHelper()
        {
            if (Sys().elevated) return CheckAndCreate();
            const std::wstring exe = ExePath();
            SHELLEXECUTEINFOW info{ sizeof(info) };
            info.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
            info.lpVerb = L"runas";
            info.lpFile = exe.c_str();
            info.lpParameters = L"--startup-restore";
            info.nShow = SW_HIDE;
            if (!ShellExecuteExW(&info))
                return GetLastError() == ERROR_CANCELLED ? StartupState::Declined : StartupState::Unavailable;
            if (!info.hProcess) return StartupState::Unavailable;

            DWORD code = 0;
            const bool finished = WaitForSingleObject(info.hProcess, INFINITE) == WAIT_OBJECT_0 &&
                                  GetExitCodeProcess(info.hProcess, &code);
            CloseHandle(info.hProcess);
            if (finished && code == static_cast<DWORD>(StartupState::Existing)) return StartupState::Existing;
            if (finished && code == static_cast<DWORD>(StartupState::Created)) return StartupState::Created;
            return StartupState::Unavailable;
        }

        void Prepare(std::atomic<StartupState>& state, StartupState previous)
        {
            if (!state.compare_exchange_strong(previous, StartupState::Preparing)) return;
            state.store(ElevatedHelper());
        }

        struct Apartment
        {
            HRESULT result = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
            ~Apartment() { if (SUCCEEDED(result)) CoUninitialize(); }
        };
    }

    Startup::Startup(bool check)
        : state_(std::make_shared<std::atomic<StartupState>>(check ? StartupState::Checking : StartupState::Skipped))
    {
        if (!check) return;
        std::thread([state = state_] {
            const Apartment apartment;
            const RestoreInventory point = SUCCEEDED(apartment.result) ? FindRestorePoint() : RestoreInventory::Unavailable;
            if (point == RestoreInventory::Empty && Sys().elevated)
                Prepare(*state, StartupState::Checking);
            else
            {
                auto expected = StartupState::Checking;
                state->compare_exchange_strong(expected, point == RestoreInventory::Existing ? StartupState::Existing :
                    point == RestoreInventory::Empty ? StartupState::AwaitingStart :
                    point == RestoreInventory::AccessDenied && !Sys().elevated ? StartupState::NeedsAdmin : StartupState::Unavailable);
            }
        }).detach();
    }

    void Startup::CheckAsAdmin()
    {
        auto expected = State();
        if (expected != StartupState::NeedsAdmin && expected != StartupState::AwaitingStart) return;
        if (!state_->compare_exchange_strong(expected, StartupState::Preparing)) return;
        std::thread([state = state_] {
            const Apartment apartment;
            state->store(SUCCEEDED(apartment.result) ? ElevatedHelper() : StartupState::Unavailable);
        }).detach();
    }

    void Startup::Skip()
    {
        auto expected = State();
        if (expected == StartupState::Checking || expected == StartupState::NeedsAdmin)
            state_->compare_exchange_strong(expected, StartupState::Skipped);
    }

    bool Startup::Finished(StartupState state)
    {
        return state != StartupState::Checking && state != StartupState::NeedsAdmin &&
               state != StartupState::Preparing && state != StartupState::AwaitingStart;
    }

    const char* Startup::Message(StartupState state)
    {
        switch (state)
        {
        case StartupState::Checking: return "Checking Windows restore points";
        case StartupState::NeedsAdmin: return "Windows requires admin access to check restore points.";
        case StartupState::Preparing: return "Preparing a restore point if needed";
        case StartupState::AwaitingStart: return "Preparing a restore point if needed";
        case StartupState::Existing: return "Windows has a restore point.";
        case StartupState::Created: return "Restore point created.";
        case StartupState::Unavailable: return "A restore point could not be verified or created.";
        case StartupState::Declined: return "Administrator approval was declined.";
        default: return "Opening XO";
        }
    }

    int Startup::RunHelper()
    {
        if (!Sys().elevated) return static_cast<int>(StartupState::Unavailable);
        const Apartment apartment;
        return static_cast<int>(SUCCEEDED(apartment.result) ? CheckAndCreate() : StartupState::Unavailable);
    }
}
