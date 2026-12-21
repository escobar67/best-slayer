using UnrealBuildTool;

public class BestSlayer : ModuleRules
{
	public BestSlayer(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput",
			"Json", "JsonUtilities",
			// HUD de combat et écran des cartes (UI/, dessinés en C++ dans NativePaint)
			"UMG", "Slate", "SlateCore"
		});
	}
}
