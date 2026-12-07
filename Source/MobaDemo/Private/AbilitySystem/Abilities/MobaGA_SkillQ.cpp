#include "AbilitySystem/Abilities/MobaGA_SkillQ.h"
#include "AbilitySystemComponent.h"
#include "Character/MobaCharacterBase.h"
#include "Engine/OverlapResult.h"
#include "GameplayEffect.h"
#include "MobaGameplayTags.h"

UMobaGA_SkillQ::UMobaGA_SkillQ()
{
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;

	StartupInputTag = MobaTags::Ability_Skill_Q;
	HitEventTag = MobaTags::Event_Combat_SkillQHit;
	ActivationOwnedTags.AddTag(MobaTags::State_Combat_Casting);
	ActivationBlockedTags.AddTag(MobaTags::State_Combat_Casting);
	BaseDamage = 80.0f;
	AttackDamageScale = 1.2f;

	FGameplayTagContainer AssetTagContainer;
	AssetTagContainer.AddTag(MobaTags::Ability_Skill_Q);
	AssetTagContainer.AddTag(MobaTags::Ability_Combat_Interruptible);
	SetAssetTags(AssetTagContainer);
}

void UMobaGA_SkillQ::ResolveHit(AMobaCharacterBase& SourceCharacter)
{
	UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo();
	if (!SourceASC || SkillRadius <= 0.0f)
	{
		return;
	}
	FGameplayCueParameters Impact;
	Impact.Location = GetAttackCenter(SourceCharacter, SkillForwardOffset);
	Impact.RawMagnitude = SkillRadius;
	SourceASC->ExecuteGameplayCue(MobaTags::GameplayCue_Combat_SkillQImpact, Impact);

	TArray<FOverlapResult> Overlaps;
	FindPawnOverlaps(SourceCharacter, SkillForwardOffset, SkillRadius, Overlaps);

	const float Damage = CalculateSkillDamage();
	TSet<AMobaCharacterBase*> HitEnemies;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		if (!IsActive())
		{
			return;
		}

		AMobaCharacterBase* Enemy = Cast<AMobaCharacterBase>(Overlap.GetActor());
		if (!SourceCharacter.IsHostileTo(Enemy) || Enemy->IsDead() || HitEnemies.Contains(Enemy))
		{
			continue;
		}

		HitEnemies.Add(Enemy);
		ApplyDamageToTarget(Enemy, Damage);

		if (!IsValid(Enemy) || Enemy->IsDead() || !IsValid(StunEffectClass) || !IsActive())
		{
			continue;
		}

		UAbilitySystemComponent* TargetASC = Enemy->GetAbilitySystemComponent();
		if (!IsValid(SourceASC) || !IsValid(TargetASC) || TargetASC->GetAvatarActor() != Enemy)
		{
			continue;
		}

		const FGameplayEffectSpecHandle StunSpec = MakeOutgoingGameplayEffectSpec(StunEffectClass, GetAbilityLevel());
		if (StunSpec.IsValid())
		{
			SourceASC->ApplyGameplayEffectSpecToTarget(*StunSpec.Data, TargetASC);
		}
	}
}
