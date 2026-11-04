using UnrealBuildTool;

public class RomanianPCGEditorTarget : TargetRules
{
    public RomanianPCGEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V7;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("RomanianPCG");
    }
}
