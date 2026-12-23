#include "AbilitySystem/MobaAbilityQuery.h"

#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "GameplayEffect.h"

FMobaAbilityQuery::FMobaAbilityQuery(const UMobaAbilitySystemComponent& InASC, const FGameplayTag& Input)
    : ASC(InASC)
{
	const auto* Spec = ASC.FindAbilityByInputTag(Input);
	if (!Spec)
		return;

	Handle = Spec->Handle;
	DefaultAbility = Spec->Ability.Get();
	// CheckCost reads the definition. CanActivateAbility must query the live instance when available.
	if (!Spec->IsActive())
	{
		IdleAbility = Spec->GetPrimaryInstance();
		if (!IdleAbility)
			IdleAbility = DefaultAbility;
	}
}

const UMobaGameplayAbility* FMobaAbilityQuery::Definition() const
{
	return Cast<UMobaGameplayAbility>(DefaultAbility);
}

bool FMobaAbilityQuery::CanAfford() const
{
	const auto* Info = ASC.AbilityActorInfo.Get();
	return DefaultAbility && Info && DefaultAbility->CheckCost(Handle, Info);
}

bool FMobaAbilityQuery::CanActivate() const
{
	const auto* Info = ASC.AbilityActorInfo.Get();
	return IdleAbility && Info && Info->AvatarActor.IsValid() && IdleAbility->CanActivateAbility(Handle, Info);
}

bool FMobaAbilityQuery::Cooldown(float& OutRemaining, float& OutDuration) const
{
	OutRemaining = 0.0f;
	OutDuration = 0.0f;
	const UMobaGameplayAbility* Ability = Definition();
	const FGameplayTagContainer* CooldownTags = Ability ? Ability->GetCooldownTags() : nullptr;
	if (!CooldownTags || !ASC.HasAnyMatchingGameplayTags(*CooldownTags))
	{
		return false;
	}

	const FGameplayEffectQuery Query = FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(*CooldownTags);
	for (const TPair<float, float>& Timing : ASC.GetActiveEffectsTimeRemainingAndDuration(Query))
	{
		if (Timing.Key > OutRemaining)
		{
			OutRemaining = Timing.Key;
			OutDuration = Timing.Value;
		}
	}
	return true;
}
