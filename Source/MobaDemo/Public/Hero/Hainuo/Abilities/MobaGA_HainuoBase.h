#pragma once
#include "Hero/Common/MobaHeroSkill.h"
#include "MobaGA_HainuoBase.generated.h"

UCLASS(Abstract)
class MOBADEMO_API UMobaGA_HainuoBase : public UMobaHeroSkill
{
	GENERATED_BODY()
  public:
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
	                                const FGameplayTagContainer* SourceTags = nullptr,
	                                const FGameplayTagContainer* TargetTags = nullptr,
	                                FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

  protected:
	virtual UAnimMontage* PrepareAttack(AActor* Source) override;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<class AMobaProjectileBase> Shot;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> MarkEffect;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> Haste;
	UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> Recall;
	UPROPERTY(EditDefaultsOnly) TObjectPtr<UAnimMontage> Sweep;

	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<UGameplayEffect> Slow;
	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<UGameplayEffect> HalfHaste;
	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<class AMobaHainuoBolt> ExtraShot;
	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<UGameplayEffect> HalfMelee;
	UPROPERTY(EditDefaultsOnly)
	TSubclassOf<UGameplayEffect> FullMelee;
};
