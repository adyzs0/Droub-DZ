using System.IO;
using UnrealBuildTool;

public class Droub : ModuleRules
{
	public Droub(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		bUseUnity = false;
		// Portable rules, also compiled by Tests/ without Unreal.
		PublicIncludePaths.Add(Path.Combine(ModuleDirectory, "..", "Core"));
		PublicDependencyModuleNames.AddRange(new string[] {
			"Core", "CoreUObject", "Engine", "InputCore", "Slate", "SlateCore", "UMG", "ProceduralMeshComponent", "AudioMixer"
		});
	}
}
