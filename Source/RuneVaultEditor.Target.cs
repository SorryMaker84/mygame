using UnrealBuildTool;

public class RuneVaultEditorTarget : TargetRules
{
    public RuneVaultEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V7;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
        ExtraModuleNames.AddRange(new[] { "RuneVault", "RuneVaultCourseEditor" });
    }
}
