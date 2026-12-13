#include "AbilitySystem/Abilities/MobaGA_AreaImpact.h"
#include "MobaGameplayTags.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Character/MobaCharacterBase.h"
#include "Engine/OverlapResult.h"
#include "GameplayEffect.h"

void UMobaGA_AreaImpact::ResolveHit_Implementation(AActor* Source)
{
	if (!IsActive() || !HasAuthority(&CurrentActivationInfo) || !IsValid(Source))
	{
		return;
	}
	const AActor& SourceCharacter = *Source;
	UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo();
	if (!SourceASC || SkillRadius <= 0.0f)
	{
		return;
	}
	if (ImpactCueTag.IsValid())
	{
		FGameplayCueParameters Impact;
		Impact.Location = GetAttackCenter(SourceCharacter, SkillForwardOffset);
		Impact.RawMagnitude = SkillRadius;
		Impact.Instigator = Source;
		SourceASC->ExecuteGameplayCue(ImpactCueTag, Impact);
	}

	TArray<FOverlapResult> Overlaps;
	FindPawnOverlaps(SourceCharacter, SkillForwardOffset, SkillRadius, Overlaps);

	const float Damage = CalculateSkillDamage();
	const TArray<TSubclassOf<UGameplayEffect>> TargetEffects = GetTargetEffectClasses();
	TSet<AActor*> HitEnemies;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		if (!IsActive())
		{
			return;
		}

		AActor* Enemy = Overlap.GetActor();
		if (!CanHit(Source, Enemy) || HitEnemies.Contains(Enemy))
		{
			continue;
		}

		HitEnemies.Add(Enemy);
		ApplyDamageToTarget(Enemy, Damage);

		if (!CanHit(Source, Enemy) || !IsActive())
		{
			continue;
		}

		if (CastChecked<IMobaCombatUnitInterface>(Enemy)->GetUnitTypeTag().MatchesAny(
		        AdditionalEffectsBlockedUnitTypes))
			continue;
		UAbilitySystemComponent* TargetASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Enemy);
		if (!IsValid(SourceASC) || !IsValid(TargetASC) || TargetASC->GetAvatarActor() != Enemy ||
		    !CanApplyCrowdControl(Enemy))
		{
			continue;
		}

		for (const TSubclassOf<UGameplayEffect>& Effect : TargetEffects)
		{
			if (!IsActive() || !CanHit(Source, Enemy) || TargetASC->GetAvatarActor() != Enemy)
			{
				break;
			}
			if (const FGameplayEffectSpecHandle Spec = MakeOutgoingGameplayEffectSpec(Effect, GetAbilityLevel());
			    Spec.IsValid())
			{
				SourceASC->ApplyGameplayEffectSpecToTarget(*Spec.Data, TargetASC);
			}
		}
	}
}

bool UMobaGA_AreaImpact::GetPreviewInfo_Implementation(FMobaAbilityPreviewInfo& OutInfo) const
{
	OutInfo.Shape = EMobaAbilityPreviewType::Circle;
	OutInfo.Radius = SkillRadius;
	OutInfo.ForwardOffset = SkillForwardOffset;
	return SkillRadius > 0.0f;
}

TArray<TSubclassOf<UGameplayEffect>> UMobaGA_AreaImpact::GetTargetEffectClasses() const
{
	return AdditionalTargetEffects;
}

UMobaGA_AreaImpact::UMobaGA_AreaImpact()
{
	AdditionalEffectsBlockedUnitTypes.AddTag(MobaTags::Unit_Structure);
}
