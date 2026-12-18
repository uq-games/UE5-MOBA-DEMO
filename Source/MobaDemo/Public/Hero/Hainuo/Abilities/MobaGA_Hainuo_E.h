#pragma once
#include "Hero/Hainuo/Abilities/MobaGA_HainuoBase.h"
#include "MobaGA_Hainuo_E.generated.h"

UCLASS()
class MOBADEMO_API UMobaGA_Hainuo_E : public UMobaGA_HainuoBase
{
	GENERATED_BODY()
  public:
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
	                                const FGameplayTagContainer* SourceTags = nullptr,
	                                const FGameplayTagContainer* TargetTags = nullptr,
	                                FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
	                        const FGameplayAbilityActivationInfo Activation, bool bReplicate, bool bCancelled) override;
	virtual bool UsesStagedMotion() const override { return true; }
	virtual bool BeginSequence(AActor* Source) override;
	void ResolveDomain();
	FActiveGameplayEffectHandle Protection;
};
