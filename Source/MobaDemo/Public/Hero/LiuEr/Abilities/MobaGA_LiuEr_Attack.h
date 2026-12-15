#pragma once
#include "Hero/LiuEr/Abilities/MobaGA_LiuErBase.h"
#include "MobaGA_LiuEr_Attack.generated.h"

UCLASS()
class MOBADEMO_API UMobaGA_LiuEr_Attack : public UMobaGA_LiuErBase
{
	GENERATED_BODY()
  public:
	virtual UAnimMontage* PrepareAttack(AActor* Source) override;
	virtual bool BeginSequence(AActor* Source) override;
	virtual void ResolveHit_Implementation(AActor* Source) override;
	bool bEnhanced = false, bComboCrit = false, bAwarded = false;
	TWeakObjectPtr<AActor> ComboTarget;
	virtual void Advance() override;
};
