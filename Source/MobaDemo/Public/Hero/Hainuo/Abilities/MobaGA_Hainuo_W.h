#pragma once
#include "Hero/Hainuo/Abilities/MobaGA_HainuoBase.h"
#include "MobaGA_Hainuo_W.generated.h"

UCLASS()
class MOBADEMO_API UMobaGA_Hainuo_W : public UMobaGA_HainuoBase
{
	GENERATED_BODY()
  public:
	virtual UAnimMontage* PrepareAttack(AActor* Source) override;
	virtual void ResolveHit_Implementation(AActor* Source) override;
	virtual bool UsesStagedMotion() const override { return true; }
	virtual bool BeginSequence(AActor* Source) override;
	virtual void DecoratePreview(const AMobaHeroCharacter& Owner, FMobaIndicatorState& State) const override;
};
