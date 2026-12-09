using UnrealBuildTool;

public class CodexPickupEditorTarget : TargetRules
{
    public CodexPickupEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V7;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
        ExtraModuleNames.Add("CodexPickup");
    }
}
