#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "GameplayEffect.h"
#include "GameplayTagContainer.h"

UMobaAbilitySystemComponent::UMobaAbilitySystemComponent()
{
}

void UMobaAbilitySystemComponent::GrantStartupAbilities(const TArray<TSubclassOf<UGameplayAbility>>& StartupAbilities)
{
	if (!IsOwnerActorAuthoritative())
	{
		return;
	}

	for (const TSubclassOf<UGameplayAbility>& AbilityClass : StartupAbilities)
	{
		if (!IsValid(AbilityClass) || AbilityClass->HasAnyClassFlags(CLASS_Abstract) || FindAbilitySpecFromClass(AbilityClass))
		{
			continue;
		}

		FGameplayAbilitySpec AbilitySpec(AbilityClass, 1);
		const UMobaGameplayAbility* MobaAbility = Cast<UMobaGameplayAbility>(AbilitySpec.Ability);
		if (MobaAbility && MobaAbility->StartupInputTag.IsValid())
		{
			AbilitySpec.GetDynamicSpecSourceTags().AddTag(MobaAbility->StartupInputTag);
		}
		GiveAbility(AbilitySpec);
	}
}

bool UMobaAbilitySystemComponent::TryActivateAbilityByInputTag(const FGameplayTag& InputTag)
{
	FScopedAbilityListLock ActiveScopeLock(*this);
	const FGameplayAbilitySpec* Spec = FindAbilityByInputTag(InputTag);
	return Spec && !Spec->IsActive() && TryActivateAbility(Spec->Handle);
}

const UMobaGameplayAbility* UMobaAbilitySystemComponent::GetAbilityByInputTag(const FGameplayTag& InputTag) const
{
	const FGameplayAbilitySpec* Spec = FindAbilityByInputTag(InputTag);
	return Spec ? Cast<UMobaGameplayAbility>(Spec->Ability.Get()) : nullptr;
}

bool UMobaAbilitySystemComponent::CanAffordAbilityByInputTag(const FGameplayTag& InputTag) const
{
	const FGameplayAbilitySpec* Spec = FindAbilityByInputTag(InputTag);
	return Spec && Spec->Ability && AbilityActorInfo.IsValid()
		&& Spec->Ability->CheckCost(Spec->Handle, AbilityActorInfo.Get());
}

bool UMobaAbilitySystemComponent::CanActivateAbilityByInputTag(const FGameplayTag& InputTag) const
{
	const FGameplayAbilitySpec* Spec = FindAbilityByInputTag(InputTag);
	const UGameplayAbility* Ability = Spec ? Spec->GetPrimaryInstance() : nullptr;
	if (!Ability && Spec)
	{
		Ability = Spec->Ability.Get();
	}
	return Ability && !Spec->IsActive() && AbilityActorInfo.IsValid() && AbilityActorInfo->AvatarActor.IsValid()
		&& Ability->CanActivateAbility(Spec->Handle, AbilityActorInfo.Get());
}

bool UMobaAbilitySystemComponent::GetAbilityCooldown(const FGameplayTag& InputTag, float& OutRemaining, float& OutDuration) const
{
	OutRemaining = 0.0f;
	OutDuration = 0.0f;
	const UMobaGameplayAbility* Ability = GetAbilityByInputTag(InputTag);
	const FGameplayTagContainer* CooldownTags = Ability ? Ability->GetCooldownTags() : nullptr;
	if (!CooldownTags || !HasAnyMatchingGameplayTags(*CooldownTags))
	{
		return false;
	}

	const FGameplayEffectQuery Query = FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(*CooldownTags);
	for (const TPair<float, float>& Timing : GetActiveEffectsTimeRemainingAndDuration(Query))
	{
		if (Timing.Key > OutRemaining)
		{
			OutRemaining = Timing.Key;
			OutDuration = Timing.Value;
		}
	}
	return true;
}

const FGameplayAbilitySpec* UMobaAbilitySystemComponent::FindAbilityByInputTag(const FGameplayTag& InputTag) const
{
	if (!InputTag.IsValid())
	{
		return nullptr;
	}
	return GetActivatableAbilities().FindByPredicate([&InputTag](const FGameplayAbilitySpec& Spec)
	{
		return Spec.GetDynamicSpecSourceTags().HasTagExact(InputTag)
			|| (Spec.Ability && Spec.Ability->GetAssetTags().HasTagExact(InputTag));
	});
}
