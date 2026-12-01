#include "Modules/ModuleManager.h"
#include "HAL/PlatformProcess.h"
#include "OnlineSubsystem.h"
#include "OnlineSubsystemNames.h"

class FWhosDrivingSteamBootModule : public IModuleInterface
{
public:
    virtual void StartupModule() override
    {
#if PLATFORM_WINDOWS
        if (!FPlatformProcess::IsApplicationRunning(TEXT("steam.exe")))
        {
            UE_LOG(LogTemp, Log, TEXT("SteamBoot: Steam client not running, skipping Steam"));
            return;
        }
        if (!FModuleManager::Get().LoadModule(TEXT("OnlineSubsystem")))
        {
            UE_LOG(LogTemp, Error, TEXT("SteamBoot: failed to load OnlineSubsystem module"));
            return;
        }
        IOnlineSubsystem* steam = IOnlineSubsystem::Get(STEAM_SUBSYSTEM);
        UE_LOG(LogTemp, Log, TEXT("SteamBoot: Steam OSS %s"), steam ? TEXT("initialized") : TEXT("failed"));
#endif
    }
};

IMPLEMENT_MODULE(FWhosDrivingSteamBootModule, WhosDrivingSteamBoot)
