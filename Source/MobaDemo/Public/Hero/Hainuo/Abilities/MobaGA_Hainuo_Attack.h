#pragma once
#include "Hero/Hainuo/Abilities/MobaGA_HainuoBase.h"
#include "MobaGA_Hainuo_Attack.generated.h"

UCLASS()
class MOBADEMO_API UMobaGA_Hainuo_Attack : public UMobaGA_HainuoBase
{
	GENERATED_BODY()
  public:
	virtual UAnimMontage* PrepareAttack(AActor* Source) override;
	virtual float GetCastRangeFor(const UAbilitySystemComponent& ASC) const override;
	virtual void ResolveHit_Implementation(AActor* Source) override;
};
