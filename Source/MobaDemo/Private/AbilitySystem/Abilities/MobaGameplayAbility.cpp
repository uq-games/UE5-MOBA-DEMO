#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "AbilitySystem/MobaAttributeSet.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "GameplayEffect.h"
#include "MobaGameplayTags.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

void UMobaGameplayAbility::CommitExecute(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	FGameplayAbilityActivationInfo ActivationInfo)
{
	Super::CommitExecute(Handle, ActorInfo, ActivationInfo);
	if (ActivationSound && ActorInfo && ActorInfo->IsLocallyControlled() && ActorInfo->AvatarActor.IsValid() &&
		ActorInfo->AvatarActor->GetNetMode() != NM_DedicatedServer)
		UGameplayStatics::PlaySound2D(ActorInfo->AvatarActor.Get(), ActivationSound);
}

UMobaGameplayAbility::UMobaGameplayAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	bServerRespectsRemoteAbilityCancellation = false;
	ActivationBlockedTags.AddTag(MobaTags::State_Match_Ended);
	ActivationBlockedTags.AddTag(MobaTags::State_Dead);
	ActivationBlockedTags.AddTag(MobaTags::State_CrowdControl_Stun);
}

bool UMobaGameplayAbility::GetPreviewInfo_Implementation(FMobaAbilityPreviewInfo& OutInfo) const
{
	OutInfo = FMobaAbilityPreviewInfo();
	return false;
}

float UMobaGameplayAbility::CalculateSkillDamage() const
{
	float AbilityPower = 0.f;
	float AttackDamage = 0.0f;
	if (const UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo())
	{
		if (const UMobaAttributeSet* AttributeSet = SourceASC->GetSet<UMobaAttributeSet>())
		{
			AbilityPower = AttributeSet->GetAbilityPower();
			AttackDamage = AttributeSet->GetAttackDamage();
		}
	}

	return FMath::Max(BaseDamage + AttackDamage * AttackDamageScale + AbilityPower * AbilityPowerScale, 0.0f);
}

bool UMobaGameplayAbility::ApplyDamageToTarget(AActor* TargetActor, float DamageAmount) const
{
	if (!IsActive() || !HasAuthority(&CurrentActivationInfo) || !IsValid(TargetActor) || !IsValid(DamageEffectClass)
		|| !FMath::IsFinite(DamageAmount) || DamageAmount <= 0.0f)
	{
		return false;
	}

	UAbilitySystemComponent* SourceASC = GetAbilitySystemComponentFromActorInfo();
	UAbilitySystemComponent* TargetASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(TargetActor);
	if (!IsValid(SourceASC) || SourceASC->GetAvatarActor() != GetAvatarActorFromActorInfo()
		|| !IsValid(TargetASC) || TargetASC->GetAvatarActor() != TargetActor)
	{
		return false;
	}

	const FGameplayEffectSpecHandle Spec = MakeOutgoingGameplayEffectSpec(DamageEffectClass, GetAbilityLevel());
	if (!Spec.IsValid())
	{
		return false;
	}

	UAbilitySystemBlueprintLibrary::AssignTagSetByCallerMagnitude(Spec, MobaTags::Data_Damage, DamageAmount);
	return SourceASC->ApplyGameplayEffectSpecToTarget(*Spec.Data, TargetASC).WasSuccessfullyApplied();
}
