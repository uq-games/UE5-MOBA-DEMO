#include "AbilitySystem/Abilities/MobaGA_SkillQ.h"
#include "MobaGameplayTags.h"

UMobaGA_SkillQ::UMobaGA_SkillQ()
{
	StartupInputTag = MobaTags::Ability_Skill_Q;
	HitEventTag = MobaTags::Event_Combat_SkillQHit;
	ActivationOwnedTags.AddTag(MobaTags::State_Combat_Casting);
	ActivationBlockedTags.AddTag(MobaTags::State_Combat_Casting);
	ImpactCueTag = MobaTags::GameplayCue_Combat_SkillQImpact;
	BaseDamage = 80.0f;
	AttackDamageScale = 1.2f;

	FGameplayTagContainer AssetTagContainer;
	AssetTagContainer.AddTag(MobaTags::Ability_Skill_Q);
	AssetTagContainer.AddTag(MobaTags::Ability_Combat_Interruptible);
	SetAssetTags(AssetTagContainer);
}

TArray<TSubclassOf<UGameplayEffect>> UMobaGA_SkillQ::GetTargetEffectClasses() const
{
	if (AdditionalTargetEffects.IsEmpty() && StunEffectClass)
	{
		return {StunEffectClass};
	}
	return Super::GetTargetEffectClasses();
}
