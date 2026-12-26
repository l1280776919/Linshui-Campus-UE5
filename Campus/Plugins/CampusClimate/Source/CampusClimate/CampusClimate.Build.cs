using UnrealBuildTool;

public class CampusClimate : ModuleRules
{
    public CampusClimate(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new string[] {
            "Core", "CoreUObject", "Engine", "InputCore", "Slate", "SlateCore",
            "ApplicationCore", "ProceduralMeshComponent", "Json"
        });
    }
}
