using UnrealBuildTool;

public class DarkerRunTarget : TargetRules
{
    public DarkerRunTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V5;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_5;
        ExtraModuleNames.Add("DarkerRun");
    }
}
