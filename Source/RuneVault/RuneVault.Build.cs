using UnrealBuildTool;

public class RuneVault : ModuleRules
{
    public RuneVault(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput",
            "GameplayAbilities", "GameplayTags", "GameplayTasks", "AIModule", "NavigationSystem", "UMG"
        });
        PrivateDependencyModuleNames.AddRange(new[] { "Slate", "SlateCore", "PhysicsCore", "NetCore", "Niagara", "ApplicationCore" });
    }
}
