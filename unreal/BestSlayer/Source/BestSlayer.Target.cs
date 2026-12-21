using UnrealBuildTool;

public class BestSlayerTarget : TargetRules
{
	public BestSlayerTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("BestSlayer");
	}
}
