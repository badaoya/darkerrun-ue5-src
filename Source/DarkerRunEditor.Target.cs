using UnrealBuildTool;

public class DarkerRunEditorTarget : TargetRules
{
    public DarkerRunEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V5;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_5;
        ExtraModuleNames.Add("DarkerRun");
    }
}
