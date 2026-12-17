using UnrealBuildTool;
public class DeadAirEditorTarget : TargetRules {
    public DeadAirEditorTarget(TargetInfo Target) : base(Target) {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("DeadAir");
    }
}
