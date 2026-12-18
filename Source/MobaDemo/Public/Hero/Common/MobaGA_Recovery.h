#pragma once

#include "AbilitySystem/Abilities/MobaGameplayAbility.h"
#include "MobaGA_Recovery.generated.h"

class AMobaHeroCharacter;
struct FOnAttributeChangeData;

/** Server-only, non-channelled utility. ActiveEffect owns the persistent tag and GameplayCue. */
UCLASS()
class MOBADEMO_API UMobaGA_Recovery : public UMobaGameplayAbility
{
	GENERATED_BODY()
public:
	UMobaGA_Recovery();

protected:
	virtual void ActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
	                             FGameplayAbilityActivationInfo Activation, const FGameplayEventData* Data) override;
	virtual void EndAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
	                        FGameplayAbilityActivationInfo Activation, bool bReplicate, bool bCancelled) override;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> ActiveEffect;

private:
	void RestorePulse();
	void RefreshPreview();
	void OnVitalsChanged(const FOnAttributeChangeData& Change);
	TWeakObjectPtr<AMobaHeroCharacter> Recipient;
	FActiveGameplayEffectHandle ActiveState;
	FTimerHandle PulseHandle;
	int32 Remaining = 0;
};
