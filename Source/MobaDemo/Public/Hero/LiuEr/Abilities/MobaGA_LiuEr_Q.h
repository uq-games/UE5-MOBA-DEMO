#pragma once
#include "Hero/LiuEr/Abilities/MobaGA_LiuErBase.h"
#include "MobaGA_LiuEr_Q.generated.h"

UCLASS()
class MOBADEMO_API UMobaGA_LiuEr_Q : public UMobaGA_LiuErBase
{
	GENERATED_BODY()
  public:
	virtual bool PreviewFor(const UAbilitySystemComponent& ASC, FMobaAbilityPreviewInfo& Out) const override;
	virtual void ResolveHit_Implementation(AActor* Source) override;
};
