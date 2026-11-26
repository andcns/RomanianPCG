using UnrealBuildTool;
public class CampAtlasPainter : ModuleRules
{
    public CampAtlasPainter(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine" });
        PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore", "UnrealEd", "MeshDescription", "StaticMeshDescription", "AssetRegistry" });
    }
}
