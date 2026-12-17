using UnrealBuildTool;
using System.IO;
public class DeadAir : ModuleRules {
    public DeadAir(ReadOnlyTargetRules Target) : base(Target) {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new string[] {"Core","CoreUObject","Engine","InputCore","ProceduralMeshComponent","Slate","SlateCore","ApplicationCore","Sockets","Json"});
        bool HasDLSS = Target.Platform == UnrealTargetPlatform.Win64 && Target.ProjectFile != null && File.Exists(Path.Combine(Target.ProjectFile.Directory.FullName,"Plugins","DLSS","DLSS.uplugin"));
        PublicDefinitions.Add("DEADAIR_WITH_DLSS=" + (HasDLSS ? "1" : "0"));
        if (HasDLSS) PrivateDependencyModuleNames.Add("DLSSBlueprint");
    }
}
