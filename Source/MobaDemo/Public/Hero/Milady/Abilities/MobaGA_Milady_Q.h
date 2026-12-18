#pragma once
#include "Hero/Milady/Abilities/MobaGA_MiladyBase.h"
#include "MobaGA_Milady_Q.generated.h"

UCLASS()
class MOBADEMO_API UMobaGA_Milady_Q : public UMobaGA_MiladyBase
{
	GENERATED_BODY()
  public:
	virtual void ResolveHit_Implementation(AActor* Source) override;
	virtual bool PreviewFor(const UAbilitySystemComponent& ASC, FMobaAbilityPreviewInfo& Out) const override;
	virtual bool IsRecastAvailable(const UAbilitySystemComponent& ASC) const override;
	virtual bool ShouldBypassPreviewOnPress(const UAbilitySystemComponent& ASC) const override;
	virtual bool TryHandlePressedRecast(UAbilitySystemComponent& ASC, const FGameplayTag& Input,
	                                    const FVector& Point) const override;
};
