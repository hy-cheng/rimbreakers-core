using UnrealBuildTool;
public class T3Hoops : ModuleRules
{
    public T3Hoops(ReadOnlyTargetRules target) : base(target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[]{"Core","CoreUObject","Engine","InputCore","SlateCore","Slate","UMG","MediaAssets"});
        PrivateDependencyModuleNames.AddRange(new[]{"MeshDescription","StaticMeshDescription","MeshConversion","RHI","RenderCore","ApplicationCore","InputDevice"});
        if (target.Platform == UnrealTargetPlatform.Win64) PublicSystemLibraries.Add("Xinput9_1_0.lib");
        if(target.bBuildEditor) PrivateDependencyModuleNames.AddRange(new[]{"UnrealEd","AssetRegistry","Json","MaterialUtilities"});
    }
}
