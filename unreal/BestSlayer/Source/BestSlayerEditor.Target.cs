using UnrealBuildTool;

public class BestSlayerEditorTarget : TargetRules
{
	public BestSlayerEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("BestSlayer");
	}
}
