#pragma once
#include "Hero/Common/MobaHeroSkill.h"
#include "MobaGA_MiladyBase.generated.h"

UCLASS(Abstract)
class MOBADEMO_API UMobaGA_MiladyBase : public UMobaHeroSkill
{
	GENERATED_BODY()
  public:
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
	                                const FGameplayTagContainer* SourceTags = nullptr,
	                                const FGameplayTagContainer* TargetTags = nullptr,
	                                FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

  protected:
	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<UGameplayEffect> ActivationEffect;
	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<class AMobaSignalDevice> Signal;
};
