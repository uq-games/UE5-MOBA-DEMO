#pragma once
#include "Hero/LiuEr/Abilities/MobaGA_LiuErBase.h"
#include "MobaGA_LiuEr_W.generated.h"

UCLASS()
class MOBADEMO_API UMobaGA_LiuEr_W : public UMobaGA_LiuErBase
{
	GENERATED_BODY()
  public:
	virtual bool UsesCursorData() const override { return true; }
	void ReleaseW(FVector Point);
	virtual bool BeginSequence(AActor* Source) override;
	virtual void Advance() override;
	virtual float ChargeDuration() const override { return 1.5f; }
	virtual bool TryHandleActiveInputRelease(const FGameplayTag& Input, const FVector& Point) override;
	virtual bool TryHandleCursorRedirect(const FVector& Point) override;
	virtual bool IsCharging(const UAbilitySystemComponent& ASC) const override;
};
