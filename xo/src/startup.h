#pragma once
#include <atomic>
#include <memory>

namespace xo
{
    enum class StartupState : int
    {
        Checking, NeedsAdmin, Preparing, Existing, Created, Unavailable, Declined, Skipped, AwaitingStart,
    };

    class Startup
    {
    public:
        explicit Startup(bool check);
        StartupState State() const { return state_->load(); }
        void CheckAsAdmin();
        void Skip();
        static bool Finished(StartupState state);
        static const char* Message(StartupState state);
        static int RunHelper();

    private:
        std::shared_ptr<std::atomic<StartupState>> state_;
    };
}
