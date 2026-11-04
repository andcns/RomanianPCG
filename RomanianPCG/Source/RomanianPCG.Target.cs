using UnrealBuildTool;

public class RomanianPCGTarget : TargetRules
{
    public RomanianPCGTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V7;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("RomanianPCG");
    }
}
