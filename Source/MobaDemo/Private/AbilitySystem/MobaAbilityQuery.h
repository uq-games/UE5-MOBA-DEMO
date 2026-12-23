#pragma once

#include "GameplayAbilitySpecHandle.h"

class UGameplayAbility;
class UMobaAbilitySystemComponent;
class UMobaGameplayAbility;
struct FGameplayTag;

// One synchronous read for one input. Do not retain a spec pointer across GAS calls
// or cache this view between frames. Activation still goes through the ASC.
struct FMobaAbilityQuery
{
	FMobaAbilityQuery(const UMobaAbilitySystemComponent& InASC, const FGameplayTag& Input);

	const UMobaGameplayAbility* Definition() const;
	bool CanAfford() const;
	bool CanActivate() const;
	bool Cooldown(float& OutRemaining, float& OutDuration) const;

private:
	const UMobaAbilitySystemComponent& ASC;
	FGameplayAbilitySpecHandle Handle;
	const UGameplayAbility* DefaultAbility = nullptr;
	const UGameplayAbility* IdleAbility = nullptr;
};
