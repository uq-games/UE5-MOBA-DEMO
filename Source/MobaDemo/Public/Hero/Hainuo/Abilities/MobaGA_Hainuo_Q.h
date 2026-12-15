#pragma once
#include "Hero/Hainuo/Abilities/MobaGA_HainuoBase.h"
#include "MobaGA_Hainuo_Q.generated.h"

UCLASS()
class MOBADEMO_API UMobaGA_Hainuo_Q : public UMobaGA_HainuoBase
{
	GENERATED_BODY()
  public:
	virtual bool PreviewFor(const UAbilitySystemComponent& ASC, FMobaAbilityPreviewInfo& Out) const override;
	virtual void ResolveHit_Implementation(AActor* Source) override;
	virtual void DecoratePreview(const AMobaHeroCharacter& Owner, FMobaIndicatorState& State) const override;
};
