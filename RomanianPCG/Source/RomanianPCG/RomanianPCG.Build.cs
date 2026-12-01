using UnrealBuildTool;

public class RomanianPCG : ModuleRules
{
    public RomanianPCG(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "DeveloperSettings", "UMG", "GameplayTags" });
        PrivateDependencyModuleNames.AddRange(new[] { "Slate", "SlateCore", "Json", "Niagara", "MoviePlayer" });
    }
}
