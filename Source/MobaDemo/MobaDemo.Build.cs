using UnrealBuildTool;

public class MobaDemo : ModuleRules
{
	public MobaDemo(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"GameplayAbilities",
			"GameplayTags",
			"GameplayTasks",
			"NavigationSystem",
			"AIModule",
			"UMG"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"NetCore",
			"CascadeRuntime",
			"Slate",
			"SlateCore"
		});
	}
}
