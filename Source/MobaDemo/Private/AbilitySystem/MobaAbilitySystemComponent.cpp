#include "AbilitySystem/MobaAbilitySystemComponent.h"
#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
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

const UGameplayAbility* UMobaAbilitySystemComponent::GetAbilityByInputTag(const FGameplayTag& InputTag) const
{
	const FGameplayAbilitySpec* Spec = FindAbilityByInputTag(InputTag);
	return Spec ? Spec->Ability.Get() : nullptr;
}

bool UMobaAbilitySystemComponent::CanAffordAbilityByInputTag(const FGameplayTag& InputTag) const
{
	const FGameplayAbilitySpec* Spec = FindAbilityByInputTag(InputTag);
	return Spec && Spec->Ability && AbilityActorInfo.IsValid()
		&& Spec->Ability->CheckCost(Spec->Handle, AbilityActorInfo.Get());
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
