using UnrealBuildTool;

public class MobaTools : ModuleRules
{
 public MobaTools(ReadOnlyTargetRules Target) : base(Target)
 {
  PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
  PrivateDependencyModuleNames.AddRange(new string[] {
   "Core", "CoreUObject", "Engine", "MobaDemo", "UnrealEd", "AIModule", "AIGraph", "BehaviorTreeEditor", "BlueprintGraph", "AnimGraph", "AnimGraphRuntime", "AnimationCore", "ClothingSystemRuntimeInterface", "GameplayTags", "GameplayAbilities", "UMG", "Slate", "SlateCore", "InputCore"
  });
 }
}
