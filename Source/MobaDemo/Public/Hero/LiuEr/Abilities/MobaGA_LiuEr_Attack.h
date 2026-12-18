#pragma once
#include "Hero/LiuEr/Abilities/MobaGA_LiuErBase.h"
#include "MobaGA_LiuEr_Attack.generated.h"

UCLASS()
class MOBADEMO_API UMobaGA_LiuEr_Attack : public UMobaGA_LiuErBase
{
	GENERATED_BODY()
  public:
	virtual bool IsEmpoweredHit() const override { return bEnhanced; }
	virtual bool UsesStagedMotion() const override { return bEnhanced; }
	virtual bool ReleaseAtContact() const override { return false; }
	virtual float GetCastRangeFor(const UAbilitySystemComponent& ASC) const override;
	virtual UAnimMontage* PrepareAttack(AActor* Source) override;
	virtual bool BeginSequence(AActor* Source) override;
	virtual void ResolveHit_Implementation(AActor* Source) override;

  private:
	static constexpr float LeapTime = .32f;
	virtual float ChainContactDelay() const override { return bEnhanced ? LeapTime : 0.f; }
	bool bEnhanced = false;
};
