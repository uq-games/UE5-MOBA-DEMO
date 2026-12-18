#pragma once

#include "GameplayEffect.h"
#include "MobaRecoveryEffect.generated.h"

// Shared instant effect for mana costs, recovery ticks and healing sources.
UCLASS()
class MOBADEMO_API UMobaRecoveryEffect : public UGameplayEffect
{
	GENERATED_BODY()
  public:
	UMobaRecoveryEffect();
	static bool Restore(UAbilitySystemComponent *ASC, TSubclassOf<UGameplayEffect> Effect, float Health, float Mana);
};
