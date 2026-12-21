using UnrealBuildTool;

public class BestSlayer : ModuleRules
{
	public BestSlayer(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput",
			"Json", "JsonUtilities"
		});

		// Arène (La Fonderie) : maillages procéduraux, navigation, IA de la scène de validation
		PublicDependencyModuleNames.AddRange(new string[] { "ProceduralMeshComponent", "NavigationSystem", "AIModule" });
	}
}
