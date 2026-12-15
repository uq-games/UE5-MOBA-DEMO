#pragma once
#include "Hero/Milady/Abilities/MobaGA_MiladyBase.h"
#include "MobaGA_Milady_W.generated.h"

UCLASS()
class MOBADEMO_API UMobaGA_Milady_W : public UMobaGA_MiladyBase
{
	GENERATED_BODY()
  public:
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
	                                const FGameplayTagContainer* SourceTags = nullptr,
	                                const FGameplayTagContainer* TargetTags = nullptr,
	                                FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual bool UsesCursorData() const override { return true; }
	virtual bool ValidateCursor(AActor* Source) override;
	virtual UAnimMontage* PrepareAttack(AActor* Source) override;
	virtual void ResolveHit_Implementation(AActor* Source) override;
};
