using UnrealBuildTool;

public class RuneVaultTarget : TargetRules
{
    public RuneVaultTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V7;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
        ExtraModuleNames.Add("RuneVault");
    }
}
