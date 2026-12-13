#include "AbilitySystem/Abilities/MobaGA_BasicAttack.h"
#include "MobaGameplayTags.h"

UMobaGA_BasicAttack::UMobaGA_BasicAttack()
{
	StartupInputTag = MobaTags::Ability_Attack_Basic;
	HitEventTag = MobaTags::Event_Combat_BasicAttackHit;
	ActivationOwnedTags.AddTag(MobaTags::State_Combat_Casting);
	ActivationBlockedTags.AddTag(MobaTags::State_Combat_Casting);
	BaseDamage = 0.0f;
	AttackDamageScale = 1.0f;

	FGameplayTagContainer AssetTagContainer;
	AssetTagContainer.AddTag(MobaTags::Ability_Attack_Basic);
	AssetTagContainer.AddTag(MobaTags::Ability_Combat_Interruptible);
	SetAssetTags(AssetTagContainer);
}
