using UnrealBuildTool;
public class DeadAirTarget : TargetRules {
    public DeadAirTarget(TargetInfo Target) : base(Target) {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("DeadAir");
    }
}
