using UnrealBuildTool;

public class RuneVaultCourseEditor : ModuleRules
{
    public RuneVaultCourseEditor(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PrivateIncludePaths.Add(System.IO.Path.Combine(ModuleDirectory, "..", "RuneVault"));
        PrivateDependencyModuleNames.AddRange(new[]
        {
            "Core", "CoreUObject", "Engine", "RuneVault",
            "AssetRegistry", "BlueprintGraph", "KismetCompiler", "MaterialEditor", "AnimGraph", "AnimGraphRuntime", "Kismet", "UMG", "UMGEditor", "SlateCore", "Slate", "GameplayAbilities", "GameplayTasks", "GameplayTags", "AIModule", "EnhancedInput", "InputCore", "UnrealEd"
        });
    }
}
