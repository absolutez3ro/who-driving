using UnrealBuildTool;

public class WhosDrivingSteamBoot : ModuleRules
{
    public WhosDrivingSteamBoot(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new string[] { "Core", "OnlineSubsystem" });
    }
}
